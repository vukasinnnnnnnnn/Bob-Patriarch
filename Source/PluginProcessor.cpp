#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout PatriarchProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto F = [&] (const String& id, const String& name, float lo, float hi, float def, float skew = 1.f, float step = 0.f)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                             NormalisableRange<float> (lo, hi, step, skew), def));
    };
    auto C = [&] (const String& id, const String& name, StringArray items, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };
    auto B = [&] (const String& id, const String& name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    const float lvlDef[4]  = { 0.7f, 0.6f, 0.f, 0.f };
    const float tuneDef[4] = { 0.f, 0.08f, 0.f, 0.f };
    const int   octDef[4]  = { 2, 1, 2, 2 };
    for (int i = 1; i <= 4; ++i)
    {
        const String o = "o" + String (i) + "_";
        const String n = "Osc " + String (i) + " ";
        C (o + "oct",  n + "Octave", { "32'", "16'", "8'", "4'", "2'" }, octDef[i - 1]);
        C (o + "wave", n + "Wave",   { "Triangle", "Saw", "Pulse" }, 1);
        F (o + "tune", n + "Tune",  -7.f, 7.f, tuneDef[i - 1], 1.f, 0.01f);
        F (o + "pw",   n + "Pulse Width", 0.05f, 0.95f, 0.5f);
        F (o + "lvl",  n + "Level",  0.f, 1.f, lvlDef[i - 1]);
    }
    F ("noise",  "Noise",  0.f, 1.f, 0.f);
    F ("glide",  "Glide",  0.f, 2.f, 0.f, 0.4f);
    F ("master", "Volume", 0.f, 1.f, 0.7f);

    F ("cutoff",  "Cutoff",  20.f, 18000.f, 900.f, 0.3f);
    F ("reso",    "Resonance", 0.f, 1.f, 0.25f);
    F ("spacing", "Spacing", -3.f, 3.f, 0.3f);
    F ("drive",   "Drive",   0.f, 1.f, 0.2f);
    F ("env_amt", "Filter Env Amount", -1.f, 1.f, 0.35f);
    F ("key_trk", "Key Tracking", 0.f, 1.f, 0.5f);
    C ("fmode",   "Filter Mode", { "Low-pass", "Band-pass", "High-pass" }, 0);
    C ("routing", "Filter Routing", { "Series", "Parallel" }, 1);

    F ("f_a", "Filter Attack",  0.001f, 8.f, 0.005f, 0.3f);
    F ("f_d", "Filter Decay",   0.001f, 8.f, 0.35f,  0.3f);
    F ("f_s", "Filter Sustain", 0.f, 1.f, 0.25f);
    F ("f_r", "Filter Release", 0.001f, 8.f, 0.3f,   0.3f);
    F ("a_a", "Amp Attack",  0.001f, 8.f, 0.005f, 0.3f);
    F ("a_d", "Amp Decay",   0.001f, 8.f, 0.3f,   0.3f);
    F ("a_s", "Amp Sustain", 0.f, 1.f, 0.8f);
    F ("a_r", "Amp Release", 0.001f, 8.f, 0.3f,   0.3f);

    F ("lfo_rate",  "LFO Rate", 0.05f, 30.f, 4.f, 0.4f);
    C ("lfo_shape", "LFO Shape", { "Triangle", "Saw", "Square", "S&H" }, 0);
    F ("lfo_pitch", "LFO to Pitch",  0.f, 1.f, 0.f);
    F ("lfo_cut",   "LFO to Cutoff", 0.f, 1.f, 0.f);

    F ("dly_time", "Delay Time", 0.01f, 1.5f, 0.35f, 0.5f);
    F ("dly_fb",   "Delay Feedback", 0.f, 0.95f, 0.35f);
    F ("dly_mix",  "Delay Mix", 0.f, 1.f, 0.15f);
    B ("dly_ping", "Ping-Pong", true);

    B ("arp_on",   "Arp On", false);
    C ("arp_mode", "Arp Mode", { "Up", "Down", "Up/Down", "Random" }, 0);
    C ("arp_rate", "Arp Rate", { "1/4", "1/8", "1/16", "1/32" }, 2);
    F ("arp_gate", "Arp Gate", 0.05f, 1.f, 0.6f);

    AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& q : p) layout.add (std::move (q));
    return layout;
}

PatriarchProcessor::PatriarchProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BOB_PATRIARCH", createLayout())
{
}

bp::Params PatriarchProcessor::readParams() const
{
    auto V = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto I = [&] (const char* id) { return (int) (V (id) + 0.5f); };

    bp::Params q;
    for (int i = 0; i < 4; ++i)
    {
        const String o = "o" + String (i + 1) + "_";
        auto get = [&] (const char* s) { return apvts.getRawParameterValue (o + s)->load(); };
        q.osc[i].oct   = (int) (get ("oct") + 0.5f);
        q.osc[i].wave  = (int) (get ("wave") + 0.5f);
        q.osc[i].tune  = get ("tune");
        q.osc[i].pw    = get ("pw");
        q.osc[i].level = get ("lvl");
    }
    q.noise = V ("noise");  q.glide = V ("glide");  q.master = V ("master");
    q.cutoff = V ("cutoff"); q.reso = V ("reso");   q.spacing = V ("spacing");
    q.drive = V ("drive");  q.envAmt = V ("env_amt"); q.keyTrack = V ("key_trk");
    q.fmode = I ("fmode");  q.routing = I ("routing");
    q.fA = V ("f_a"); q.fD = V ("f_d"); q.fS = V ("f_s"); q.fR = V ("f_r");
    q.aA = V ("a_a"); q.aD = V ("a_d"); q.aS = V ("a_s"); q.aR = V ("a_r");
    q.lfoRate = V ("lfo_rate"); q.lfoShape = I ("lfo_shape");
    q.lfoPitch = V ("lfo_pitch"); q.lfoCut = V ("lfo_cut");
    q.dTime = V ("dly_time"); q.dFb = V ("dly_fb"); q.dMix = V ("dly_mix");
    q.ping = V ("dly_ping") > 0.5f;
    q.arpOn = V ("arp_on") > 0.5f; q.arpMode = I ("arp_mode");
    q.arpRate = I ("arp_rate");    q.arpGate = V ("arp_gate");
    return q;
}

void PatriarchProcessor::prepareToPlay (double sampleRate, int)
{
    synth.prepare (sampleRate);
}

bool PatriarchProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void PatriarchProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    buffer.clear();
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;

    if (auto* ph = getPlayHead())
        if (auto info = ph->getPosition())
            if (auto b = info->getBpm())
                synth.setBpm (*b);

    synth.setParams (readParams());

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    int done = 0;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int t = jlimit (0, n - 1, meta.samplePosition);
        if (t > done) { synth.render (L + done, R + done, t - done); done = t; }

        if (m.isNoteOn())                                   synth.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())                             synth.noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff())    synth.allNotesOff();
        else if (m.isPitchWheel())                          synth.setBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f * 2.f);
        else if (m.isController() && m.getControllerNumber() == 1)
                                                            synth.setMod ((float) m.getControllerValue() / 127.f);
    }
    if (done < n) synth.render (L + done, R + done, n - done);
}

AudioProcessorEditor* PatriarchProcessor::createEditor() { return new PatriarchEditor (*this); }

void PatriarchProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, dest);
}

void PatriarchProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<XmlElement> xml (getXmlFromBinary (data, size));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PatriarchProcessor(); }
