#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

namespace
{
enum P { pFreq, pStruct, pBright, pDamp, pPos, pModel, pPoly, pSynth, pFx,
         pTrimBright, pTrimFm, pTrimDamp, pTrimStruct, pTrimPos, pLfo, pVol, pAudioIn, pOdd, pEven, pCount };

const char* const kIds[pCount] = { "frequency", "structure", "brightness", "damping", "position",
    "model", "polyphony", "stringSynth", "fx",
    "trimBrightness", "trimFm", "trimDamping", "trimStructure", "trimPosition",
    "lfoRate", "volume", "audioIn", "odd", "even" };

float hermite (const std::vector<float>& v, double pos)
{
    const int i = (int) pos;
    const float f = (float) (pos - i);
    const int n = (int) v.size();
    auto at = [&] (int k) { return v[(size_t) juce::jlimit (0, n - 1, k)]; };
    const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    const float c = (x1 - xm1) * 0.5f;
    const float v0 = x0 - x1;
    const float w = c + v0;
    const float a = w + v0 + (x2 - x0) * 0.5f;
    const float b = w + a;
    return ((((a * f) - b) * f + c) * f + x0);
}
}

ShimmersProcessor::ShimmersProcessor()
    : AudioProcessor (BusesProperties()
#if SHIMMERS_MUSIC_EFFECT
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
#endif
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SHIMMERS", createLayout())
{
    for (int i = 0; i < pCount; ++i)
        p[i] = apvts.getRawParameterValue (kIds[i]);
    engine = shimmers::Create();
    shimmers::Init (engine);
}

ShimmersProcessor::~ShimmersProcessor() { shimmers::Destroy (engine); }

juce::AudioProcessorValueTreeState::ParameterLayout ShimmersProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto unit = [&] (const char* id, const char* name, float def)
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def)); };
    unit ("frequency", "Frequency", 0.5f);
    unit ("structure", "Structure", 0.5f);
    unit ("brightness", "Brightness", 0.5f);
    unit ("damping", "Damping", 0.5f);
    unit ("position", "Position", 0.5f);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "model", 1 }, "Model",
        StringArray { "Modal", "Sympathetic strings", "Inharmonic string", "FM voice", "Quantized sympathetic", "String + reverb" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "polyphony", 1 }, "Polyphony", StringArray { "1", "2", "4" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "stringSynth", 1 }, "String synth", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "fx", 1 }, "String synth FX",
        StringArray { "Formant", "Chorus", "Reverb", "Formant 2", "Ensemble", "Reverb 2" }, 0));
    auto trim = [&] (const char* id, const char* name)
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (-1.0f, 1.0f), 0.0f)); };
    trim ("trimBrightness", "LFO > Brightness");
    trim ("trimFm", "LFO > FM (vibrato)");
    trim ("trimDamping", "LFO > Damping");
    trim ("trimStructure", "LFO > Structure");
    trim ("trimPosition", "LFO > Position");
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lfoRate", 1 }, "LFO rate",
        NormalisableRange<float> (0.02f, 8.0f, 0.0f, 0.35f), 0.25f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (0.0f, 1.0f), 0.8f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "audioIn", 1 }, "Audio in excites",
#if SHIMMERS_MUSIC_EFFECT
        true
#else
        false
#endif
        ));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "odd", 1 }, "Odd out", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "even", 1 }, "Even out", true));
    return l;
}

bool ShimmersProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void ShimmersProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    hostRate = sampleRate;
    shimmers::Init (engine);
    const size_t cap = (size_t) juce::jmax (8192, samplesPerBlock * 4 + 256);
    inFifo.clear();  inFifo.reserve (cap);
    outL48.clear();  outL48.reserve (cap);
    outR48.clear();  outR48.reserve (cap);
    scratchIn.assign (64, 0.0f); scratchL.assign (64, 0.0f); scratchR.assign (64, 0.0f);
    inReadPos = 0.0; outReadPos = 1.0; outCount = 0;
    monoIn.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    outBuf.setSize (2, juce::jmax (1, samplesPerBlock));
}

void ShimmersProcessor::applyParameters (int numSamples)
{
    using namespace shimmers;
    lfoPhase += (float) (numSamples / hostRate) * p[pLfo]->load();
    lfoPhase -= std::floor (lfoPhase);
    const float lfo = std::sin (lfoPhase * juce::MathConstants<float>::twoPi);
    lfoValue.store (lfo);
    auto c = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };
    Set (engine, kStructure,  c (p[pStruct]->load() + p[pTrimStruct]->load() * lfo * 0.5f));
    Set (engine, kBrightness, c (p[pBright]->load() + p[pTrimBright]->load() * lfo * 0.5f));
    Set (engine, kDamping,    c (p[pDamp]->load()   + p[pTrimDamp]->load()   * lfo * 0.5f));
    Set (engine, kPosition,   c (p[pPos]->load()    + p[pTrimPos]->load()    * lfo * 0.5f));
    Set (engine, kFrequency,  p[pFreq]->load());
    Set (engine, kFm, p[pTrimFm]->load() * lfo * 12.0f + bend);
    Set (engine, kModel, p[pModel]->load());
    const int polys[3] = { 1, 2, 4 };
    Set (engine, kPolyphony, (float) polys[juce::jlimit (0, 2, (int) p[pPoly]->load())]);
    Set (engine, kEaster, p[pSynth]->load());
    Set (engine, kFx, p[pFx]->load());
    Set (engine, kAudioIn, hasAudioInput() && p[pAudioIn]->load() > 0.5f ? 1.0f : 0.0f);
    if (knobPitchRequest.exchange (false))
    {
        noteMode.store (false);
        Set (engine, kNoteMode, 0.0f);
    }
    if (strumRequest.exchange (false))
    {
        Strum (engine);
        strumFlash.fetch_add (1);
    }
}

void ShimmersProcessor::renderEngine (const float* in, float* outL, float* outR, int n)
{
    if (std::abs (hostRate - shimmers::kEngineRate) < 0.5)
    {
        shimmers::Process (engine, in, outL, outR, (size_t) n);
        return;
    }
    // Host rate differs from 48 kHz: resample input up/down to 48 kHz and the output back.
    for (int i = 0; i < n; ++i)
        inFifo.push_back (in != nullptr ? in[i] : 0.0f);

    const double inStep = hostRate / shimmers::kEngineRate;
    const double outStep = shimmers::kEngineRate / hostRate;
    for (int i = 0; i < n; ++i)
    {
        while ((int) outReadPos + 3 >= outCount)
        {
            for (int k = 0; k < 24; ++k)
            {
                const int j = (int) inReadPos;
                const float f = (float) (inReadPos - j);
                const float a = j < (int) inFifo.size() ? inFifo[(size_t) j] : 0.0f;
                const float b = j + 1 < (int) inFifo.size() ? inFifo[(size_t) j + 1] : a;
                scratchIn[(size_t) k] = a + (b - a) * f;
                inReadPos += inStep;
            }
            shimmers::Process (engine, scratchIn.data(), scratchL.data(), scratchR.data(), 24);
            outL48.insert (outL48.end(), scratchL.begin(), scratchL.begin() + 24);
            outR48.insert (outR48.end(), scratchR.begin(), scratchR.begin() + 24);
            outCount += 24;
        }
        outL[i] = hermite (outL48, outReadPos);
        outR[i] = hermite (outR48, outReadPos);
        outReadPos += outStep;
    }
    // Drop consumed samples, keeping one behind the read position for interpolation.
    const int dropOut = juce::jmax (0, (int) outReadPos - 1);
    if (dropOut > 0)
    {
        outL48.erase (outL48.begin(), outL48.begin() + dropOut);
        outR48.erase (outR48.begin(), outR48.begin() + dropOut);
        outCount -= dropOut;
        outReadPos -= dropOut;
    }
    const int dropIn = juce::jmin ((int) inReadPos, (int) inFifo.size());
    if (dropIn > 0)
    {
        inFifo.erase (inFifo.begin(), inFifo.begin() + dropIn);
        inReadPos -= dropIn;
    }
}

void ShimmersProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    // Mono input mix (the resonator has one input).
    const float* inPtr = nullptr;
    if (numIn > 0)
    {
        if ((int) monoIn.size() < numSamples) monoIn.resize ((size_t) numSamples);   // only if the host exceeds its announced block size
        juce::FloatVectorOperations::clear (monoIn.data(), numSamples);
        for (int ch = 0; ch < numIn; ++ch)
            juce::FloatVectorOperations::addWithMultiply (monoIn.data(), buffer.getReadPointer (ch), 1.0f / (float) numIn, numSamples);
        inPtr = monoIn.data();
    }

    outBuf.setSize (2, numSamples, false, false, true);
    auto& out = outBuf;
    int pos = 0;
    auto renderTo = [&] (int end)
    {
        while (pos < end)
        {
            const int len = juce::jmin (32, end - pos);
            applyParameters (len);
            renderEngine (inPtr != nullptr ? inPtr + pos : nullptr, out.getWritePointer (0) + pos, out.getWritePointer (1) + pos, len);
            pos += len;
        }
    };

    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (0, numSamples, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            shimmers::NoteOn (engine, (float) m.getNoteNumber());
            noteMode.store (true);
            lastNote.store ((float) m.getNoteNumber());
            strumFlash.fetch_add (1);
        }
        else if (m.isPitchWheel())
        {
            bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
        }
    }
    renderTo (numSamples);
    midi.clear();

    const bool odd = p[pOdd]->load() > 0.5f, even = p[pEven]->load() > 0.5f;
    const float vol = p[pVol]->load();
    auto* l = out.getWritePointer (0);
    auto* r = out.getWritePointer (1);
    for (int i = 0; i < numSamples; ++i)
    {
        float a = l[i], b = r[i];
        if (odd && even)       { a *= vol; b *= vol; }
        else if (odd || even)  { a = b = (a + b) * 0.5f * vol; }
        else                   { a = b = 0.0f; }
        l[i] = a; r[i] = b;
    }
    buffer.clear();
    if (numOut >= 2)
    {
        buffer.copyFrom (0, 0, out, 0, 0, numSamples);
        buffer.copyFrom (1, 0, out, 1, 0, numSamples);
    }
    else if (numOut == 1)
    {
        buffer.copyFrom (0, 0, out, 0, 0, numSamples);
        buffer.addFrom (0, 0, out, 1, 0, numSamples);
        buffer.applyGain (0, 0, numSamples, 0.5f);
    }
}

void ShimmersProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void ShimmersProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ShimmersProcessor::createEditor() { return new ShimmersEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ShimmersProcessor(); }
