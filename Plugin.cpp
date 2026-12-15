#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;
using APVTS = AudioProcessorValueTreeState;

// id, nombre, min, max, default, skew
struct P { const char* id; const char* name; float lo, hi, def, skew; };
static const P params[] = {
  {"lvl1","Osc 1",0,1,0.8f,1}, {"lvl2","Osc 2",0,1,0.6f,1}, {"det2","Afin 2",-24,24,0.08f,1},
  {"lvl3","Osc 3",0,1,0.5f,1}, {"det3","Afin 3",-24,24,-12,1}, {"noise","Ruido",0,1,0,1}, {"glide","Glide",0,1,0.05f,0.5f},
  {"cutoff","Cutoff",20,12000,300,0.3f}, {"reso","Resonancia",0,1.2f,0.35f,1}, {"drive","Drive",1,10,2,0.5f},
  {"envamt","Env Filtro",0,6,3,1}, {"fdec","Decay Filtro",0.01f,4,0.35f,0.4f},
  {"fb","Feedback",0,1.5f,0,1}, {"fbtime","Tono FB ms",0.5f,50,8,0.4f},
  {"att","Attack",0.001f,3,0.005f,0.3f}, {"dec","Decay",0.01f,4,0.4f,0.4f}, {"sus","Sustain",0,1,0.8f,1}, {"rel","Release",0.01f,5,0.15f,0.4f},
  {"lforate","LFO Hz",0.05f,40,3,0.4f}, {"lfocut","LFO Filtro",0,4,0,1}, {"lfopitch","LFO Tono",0,12,0,0.4f},
  {"vol","Volumen",0,1,0.6f,1}
};
struct C { const char* id; const char* name; StringArray items; int def; };
static const std::vector<C> choices = {
  {"wave1","Onda 1",{"Sierra","Cuadrada","Triangulo"},0},
  {"wave2","Onda 2",{"Sierra","Cuadrada","Triangulo"},0},
  {"wave3","Onda 3",{"Sierra","Cuadrada","Triangulo"},1},
  {"octave","Octava",{"-2","-1","0","+1"},2},
  {"drone","Drone",{"Off","On"},0}
};

static APVTS::ParameterLayout layout() {
  APVTS::ParameterLayout l;
  for (auto& p : params)
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{p.id,1}, p.name, NormalisableRange<float>(p.lo,p.hi,0.0f,p.skew), p.def));
  for (auto& c : choices)
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{c.id,1}, c.name, c.items, c.def));
  return l;
}

static double blep(double t, double dt) {
  if (t < dt)     { t /= dt;           return t + t - t*t - 1.0; }
  if (t > 1 - dt) { t = (t - 1) / dt;  return t*t + t + t + 1.0; }
  return 0.0;
}
static float osc(double& ph, double dt, int wave) {
  ph += dt; ph -= std::floor(ph);
  if (wave == 0) return float(2*ph - 1 - blep(ph, dt));
  if (wave == 1) return float((ph < 0.5 ? 1.0 : -1.0) + blep(ph, dt) - blep(std::fmod(ph + 0.5, 1.0), dt));
  return float(4*std::abs(ph - 0.5) - 1);
}

struct Editor : AudioProcessorEditor {
  OwnedArray<Slider> knobs; OwnedArray<ComboBox> boxes; OwnedArray<Label> labels;
  OwnedArray<APVTS::SliderAttachment> sa; OwnedArray<APVTS::ComboBoxAttachment> ca;
  Editor(AudioProcessor& p, APVTS& s) : AudioProcessorEditor(p) {
    auto addLabel = [this](const String& t) {
      auto* l = labels.add(new Label({}, t)); l->setJustificationType(Justification::centred); addAndMakeVisible(l); };
    for (auto& d : params) {
      auto* k = knobs.add(new Slider(Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow));
      k->setColour(Slider::rotarySliderFillColourId, Colour(0xffe0a040));
      addAndMakeVisible(k); sa.add(new APVTS::SliderAttachment(s, d.id, *k)); addLabel(d.name);
    }
    for (auto& c : choices) {
      auto* b = boxes.add(new ComboBox()); b->addItemList(c.items, 1);
      addAndMakeVisible(b); ca.add(new APVTS::ComboBoxAttachment(s, c.id, *b)); addLabel(c.name);
    }
    setSize(770, 500);
  }
  void paint(Graphics& g) override {
    g.fillAll(Colour(0xff2b1d14));
    g.setColour(Colours::wheat); g.setFont(26.0f);
    g.drawText("MOOGBASS", getLocalBounds().removeFromTop(44), Justification::centred);
  }
  void resized() override {
    const int w = 110, h = 112;
    for (int i = 0; i < knobs.size() + boxes.size(); ++i) {
      Rectangle<int> r((i % 7)*w, 44 + (i / 7)*h, w, h);
      labels[i]->setBounds(r.removeFromTop(20));
      if (i < knobs.size()) knobs[i]->setBounds(r.reduced(4));
      else boxes[i - knobs.size()]->setBounds(r.reduced(8, 30));
    }
  }
};

struct Synth : AudioProcessor {
  APVTS state { *this, nullptr, "state", layout() };
  double sr = 88200, ph[3] {}, lfoPh = 0, note = 36, target = 36, bend = 0;
  float s[4] {}, fenv = 0, dcIn = 0, dcOut = 0;
  std::vector<float> delay; int wpos = 0;
  Array<int> held; ADSR amp; Random rnd; bool gate = false;

  Synth() : AudioProcessor(BusesProperties().withOutput("Out", AudioChannelSet::stereo(), true)) { held.ensureStorageAllocated(128); }
  float v(const char* id) const { return state.getRawParameterValue(id)->load(); }

  void prepareToPlay(double rate, int) override {
    sr = rate * 2;  // 2x sobremuestreo simple
    delay.assign(size_t(sr * 0.06), 0.0f); wpos = 0;
    amp.setSampleRate(sr); amp.reset(); held.clearQuick();
    std::fill(s, s + 4, 0.0f); fenv = dcIn = dcOut = 0; gate = false;
  }
  void releaseResources() override {}

  void midi(const MidiMessage& m) {
    if (m.isNoteOn()) {
      if (held.isEmpty()) { fenv = 1; amp.noteOn(); gate = true; }
      held.removeFirstMatchingValue(m.getNoteNumber()); held.add(m.getNoteNumber());
      target = m.getNoteNumber();
    } else if (m.isNoteOff()) {
      held.removeFirstMatchingValue(m.getNoteNumber());
      if (!held.isEmpty()) target = held.getLast();
    } else if (m.isAllNotesOff() || m.isAllSoundOff()) held.clearQuick();
    else if (m.isPitchWheel()) bend = (m.getPitchWheelValue() - 8192) / 8192.0 * 2.0;
  }

  void processBlock(AudioBuffer<float>& buf, MidiBuffer& mb) override {
    ScopedNoDenormals noDenormals;
    const float l1=v("lvl1"), l2=v("lvl2"), l3=v("lvl3"), nz=v("noise"), cut=v("cutoff"), res=v("reso"),
      drive=v("drive"), envamt=v("envamt"), fb=v("fb"), lfocut=v("lfocut"), lfopitch=v("lfopitch"), vol=v("vol");
    const double det2=v("det2"), det3=v("det3"), lfoInc=v("lforate")/sr, oct=12*((int)v("octave")-2);
    const int w1=(int)v("wave1"), w2=(int)v("wave2"), w3=(int)v("wave3");
    const bool drone = v("drone") > 0.5f;
    const double glideC = std::exp(-1.0 / (sr * (0.001 + v("glide")*0.3)));
    const float fdecC = (float) std::exp(-1.0 / (sr * v("fdec")));
    const int dlen = jlimit(1, (int)delay.size()-1, int(v("fbtime")*0.001*sr));
    amp.setParameters({v("att"), v("dec"), v("sus"), v("rel")});

    auto it = mb.begin();
    for (int i = 0; i < buf.getNumSamples(); ++i) {
      for (; it != mb.end() && (*it).samplePosition <= i; ++it) midi((*it).getMessage());
      const bool want = drone || !held.isEmpty();
      if (want && !gate) { fenv = 1; amp.noteOn(); gate = true; }
      if (!want && gate) { amp.noteOff(); gate = false; }

      float out = 0;
      for (int os = 0; os < 2; ++os) {
        note = target + (note - target) * glideC;
        lfoPh += lfoInc; lfoPh -= std::floor(lfoPh);
        const float lfo = (float) std::sin(lfoPh * MathConstants<double>::twoPi);
        const double base = note + oct + bend + lfo*lfopitch;
        auto inc = [&](double n) { return jmin(0.45, 440.0*std::pow(2.0, (n-69)/12.0)/sr); };
        const float white = rnd.nextFloat()*2 - 1;
        float mix = 0.4f*(l1*osc(ph[0], inc(base), w1) + l2*osc(ph[1], inc(base+det2), w2)
                        + l3*osc(ph[2], inc(base+det3), w3)) + nz*white + 1.0e-4f*white;
        const float d = delay[size_t((wpos - dlen + (int)delay.size()) % (int)delay.size())];
        mix = mix*drive + fb*3.0f*d;

        fenv *= fdecC;
        const float fc = jlimit(20.0f, 16000.0f, cut * std::pow(2.0f, envamt*fenv + lfocut*lfo));
        const float g = 1.0f - std::exp(-MathConstants<float>::twoPi * fc / (float)sr);
        // filtro ladder de 4 polos con saturacion
        float x = std::tanh(mix - 4.2f*res*s[3]);
        for (auto& st : s) { st += g*(x - std::tanh(st)); x = std::tanh(st); }

        const float y = s[3] * (1.0f + res) * amp.getNextSample();
        dcOut = y - dcIn + 0.9995f*dcOut; dcIn = y;  // quita DC
        delay[(size_t)wpos] = std::tanh(dcOut*1.5f);
        wpos = (wpos + 1) % (int)delay.size();
        out += 0.5f*dcOut;
      }
      out = std::tanh(out*1.5f) * vol;  // limitador de seguridad
      for (int c = 0; c < buf.getNumChannels(); ++c) buf.setSample(c, i, out);
    }
  }

  AudioProcessorEditor* createEditor() override { return new Editor(*this, state); }
  bool hasEditor() const override { return true; }
  const String getName() const override { return "MoogBass"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 5; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const String getProgramName(int) override { return {}; }
  void changeProgramName(int, const String&) override {}
  void getStateInformation(MemoryBlock& mb) override { if (auto x = state.copyState().createXml()) copyXmlToBinary(*x, mb); }
  void setStateInformation(const void* data, int n) override {
    if (auto x = getXmlFromBinary(data, n)) state.replaceState(ValueTree::fromXml(*x)); }
};

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Synth(); }
