// Dragonfly Hall Reverb: JUCE port of the original DPF/OpenGL UI.
// Uses the original Artwork.cpp pixel data and the same coordinates as UI.cpp.
// GPL-3.0-or-later, like the rest of Dragonfly Reverb.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Artwork.hpp"
#include <functional>
#include <memory>
#include <vector>
#include <cmath>

namespace DFUI
{
constexpr int W0 = 920, H0 = 345;
constexpr int KX[] = { 185, 260, 605, 680, 755, 830 };
constexpr int KY[] = { 15, 130, 245 };
constexpr int DISP_X = 355, DISP_Y = 126, DISP_W = 305, DISP_H = 207;

// Artwork data is raw BGRA.
static juce::Image makeImage (const char* data, unsigned w, unsigned h)
{
    juce::Image img (juce::Image::ARGB, (int) w, (int) h, true);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    auto* s = (const unsigned char*) data;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x)
        {
            auto* p = s + (y * w + x) * 4;
            bd.setPixelColour ((int) x, (int) y, juce::Colour::fromRGBA (p[2], p[1], p[0], p[3]));
        }
    return img;
}

struct KnobSpec { int param; const char* fmt; int x, y; };
static const KnobSpec knobSpecs[] = {
    { paramSize,       "%3.0f m",  KX[0], KY[1] },
    { paramWidth,      "%3.0f%%",  KX[1], KY[1] },
    { paramPredelay,   "%2.0f ms", KX[0], KY[2] },
    { paramDecay,      "%2.1f s",  KX[1], KY[2] },
    { paramDiffuse,    "%2.0f%%",  KX[2], KY[0] },
    { paramModulation, "%2.0f%%",  KX[3], KY[0] },
    { paramSpin,       "%2.2f Hz", KX[4], KY[0] },
    { paramWander,     "%2.1f ms", KX[5], KY[0] },
    { paramHighCut,    "%5.0f Hz", KX[3], KY[1] },
    { paramHighXover,  "%5.0f Hz", KX[4], KY[1] },
    { paramHighMult,   "%2.1f X",  KX[5], KY[1] },
    { paramLowCut,     "%4.0f Hz", KX[3], KY[2] },
    { paramLowXover,   "%4.0f Hz", KX[4], KY[2] },
    { paramLowMult,    "%2.1f X",  KX[5], KY[2] },
};

struct SliderSpec { int param; int x; const char* label; };
static const SliderSpec sliderSpecs[] = {
    { paramDry,       17,  "Dry\nLevel"   },
    { paramEarly,     57,  "Early\nLevel" },
    { paramEarlySend, 97,  "Early\nSend"  },
    { paramLate,      137, "Late\nLevel"  },
};

// ---------------------------------------------------------------- knob
class KnobComp : public juce::Component
{
public:
    KnobComp (juce::AudioParameterFloat& p, int idx, const char* f, const juce::Image& k,
              std::function<float (int)> presetVal, std::function<void()> changed)
        : param (p), index (idx), fmt (f), knob (k),
          presetValue (std::move (presetVal)), onChanged (std::move (changed)),
          att (p, [this] (float v) { value = v; repaint(); if (onChanged) onChanged(); })
    {
        setSize (75, 95);
        att.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour::fromFloatRGBA (0.90f, 0.95f, 1.0f, 1.0f));
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (param.getName (32), 0, 0, 75, 14, juce::Justification::centred, 1);

        const float norm = param.convertTo0to1 (value);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageTransformed (knob, juce::AffineTransform::rotation (
            juce::degreesToRadians (300.0f * norm), 30.0f, 30.0f).translated (10.0f, 13.0f));

        g.setColour (juce::Colour (230, 230, 230));
        g.setFont (juce::FontOptions (15.0f));
        g.drawText (juce::String::formatted (fmt, (double) value), 0, 76, 75, 16, juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        att.beginGesture();
        startNorm = param.convertTo0to1 (value);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float span = e.mods.isShiftDown() ? 800.0f : 200.0f;
        const float n = juce::jlimit (0.0f, 1.0f, startNorm - (float) e.getDistanceFromDragStartY() / span);
        att.setValueAsPartOfGesture (param.convertFrom0to1 (n));
    }
    void mouseUp (const juce::MouseEvent&) override { att.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        att.setValueAsCompleteGesture (presetValue (index));
    }

private:
    juce::AudioParameterFloat& param;
    int index;
    const char* fmt;
    juce::Image knob;
    std::function<float (int)> presetValue;
    std::function<void()> onChanged;
    float value = 0.0f, startNorm = 0.0f;
    juce::ParameterAttachment att;
};

// -------------------------------------------------------------- slider
class SliderComp : public juce::Component
{
public:
    static constexpr int OY = 122, BX = 8; // component origin y, bar x inside component
    SliderComp (juce::AudioParameterFloat& p, const SliderSpec& s, const juce::Image& handleImg,
                std::function<void()> changed)
        : param (p), spec (s), handle (handleImg), onChanged (std::move (changed)),
          att (p, [this] (float v) { value = v; repaint(); if (onChanged) onChanged(); })
    {
        setBounds (s.x - BX, OY, 40, 220);
        att.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        const float norm = param.convertTo0to1 (value);
        g.setColour (juce::Colour (230, 230, 230));
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (spec.label, 0, 8, 40, 32, juce::Justification::centred, 2);

        const int h = (int) (norm * 160.0f + 1.0f);
        if (h > 1)
        {
            g.setColour (juce::Colour (82, 148, 88));
            g.fillRect (BX, 318 - h - OY, 26, h);
        }
        g.drawImageAt (handle, BX - 2, (int) (317.0f - norm * 160.0f) - OY);

        g.setColour (juce::Colour (230, 230, 230));
        g.setFont (juce::FontOptions (15.0f));
        g.drawText (juce::String ((int) value) + "%", 2, 330 - OY - 8, 36, 16, juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override { att.beginGesture(); setFromY (e); }
    void mouseDrag (const juce::MouseEvent& e) override { setFromY (e); }
    void mouseUp (const juce::MouseEvent&) override { att.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        att.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue()));
    }

private:
    void setFromY (const juce::MouseEvent& e)
    {
        const float n = juce::jlimit (0.0f, 1.0f, (317.0f - (e.position.y + (float) OY)) / 160.0f);
        att.setValueAsPartOfGesture (param.convertFrom0to1 (n));
    }
    juce::AudioParameterFloat& param;
    SliderSpec spec;
    juce::Image handle;
    std::function<void()> onChanged;
    float value = 0.0f;
    juce::ParameterAttachment att;
};

// ---------------------------------------------------------- spectrogram
class SpecRenderer : public juce::Thread
{
public:
    explicit SpecRenderer (std::function<void (juce::Image)> cb)
        : juce::Thread ("DFSpectrogram"), done (std::move (cb)) { startThread(); }
    ~SpecRenderer() override { stopThread (3000); }

    void request (std::vector<float> v)
    {
        { const juce::ScopedLock sl (lock); pending = std::move (v); }
        notify();
    }

    void run() override
    {
        while (! threadShouldExit())
        {
            wait (-1);
            if (threadShouldExit()) break;
            std::vector<float> v;
            { const juce::ScopedLock sl (lock); v = pending; }
            if (v.empty()) continue;
            auto img = render (v);
            if (img.isValid() && ! threadShouldExit()) done (img);
        }
    }

private:
    static juce::Colour heat (float t)
    {
        const juce::Colour a (75, 75, 75), b (82, 148, 88), c (245, 235, 190);
        return t < 0.65f ? a.interpolatedWith (b, t / 0.65f)
                         : b.interpolatedWith (c, (t - 0.65f) / 0.35f);
    }

    juce::Image render (const std::vector<float>& v)
    {
        constexpr double sr = 44100.0;
        constexpr int N = 1024, W = DISP_W, H = DISP_H;
        const double T = juce::jlimit (1.5, 8.0, (double) v[paramDecay] * 1.5);
        const int total = (int) (T * sr);
        std::vector<float> mono ((size_t) total + N, 0.0f);

        {
            auto dsp = std::make_unique<DragonflyReverbDSP> (sr);
            for (int i = 0; i < (int) v.size(); ++i)
                dsp->setParameterValue ((uint32_t) i, i == (int) paramDry ? 0.0f : v[(size_t) i]);
            constexpr int B = 512;
            std::vector<float> inL (B), inR (B), outL (B), outR (B);
            for (int pos = 0; pos < total; pos += B)
            {
                const int n = std::min (B, total - pos);
                std::fill (inL.begin(), inL.end(), 0.0f);
                std::fill (inR.begin(), inR.end(), 0.0f);
                if (pos == 0) inL[0] = inR[0] = 1.0f;
                const float* in[2] = { inL.data(), inR.data() };
                float* out[2] = { outL.data(), outR.data() };
                dsp->run (in, out, (uint32_t) n);
                for (int i = 0; i < n; ++i) mono[(size_t) (pos + i)] = 0.5f * (outL[(size_t) i] + outR[(size_t) i]);
                if (threadShouldExit()) return {};
            }
        }

        juce::dsp::FFT fft (10);
        std::vector<float> win (N), data (2 * N), db ((size_t) W * H);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) (N - 1));
        const double hop = (double) total / W;
        float maxDb = -200.0f;

        for (int c = 0; c < W; ++c)
        {
            const int start = (int) (c * hop);
            std::fill (data.begin(), data.end(), 0.0f);
            for (int i = 0; i < N; ++i) data[(size_t) i] = mono[(size_t) (start + i)] * win[(size_t) i];
            fft.performFrequencyOnlyForwardTransform (data.data());
            for (int y = 0; y < H; ++y)
            {
                const double f = 20.0 * std::pow (1000.0, 1.0 - (double) y / (H - 1));
                const double fb = f / (sr / N);
                const int i0 = std::min ((int) fb, N / 2 - 2);
                const float fr = (float) (fb - i0);
                const float m = data[(size_t) i0] * (1.0f - fr) + data[(size_t) i0 + 1] * fr;
                const float d = 20.0f * std::log10 (m + 1.0e-9f);
                db[(size_t) y * W + (size_t) c] = d;
                maxDb = std::max (maxDb, d);
            }
        }

        juce::Image img (juce::Image::ARGB, W, H, false);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const float t = juce::jlimit (0.0f, 1.0f, (db[(size_t) y * W + (size_t) x] - (maxDb - 70.0f)) / 70.0f);
                bd.setPixelColour (x, y, heat (t));
            }
        return img;
    }

    std::function<void (juce::Image)> done;
    juce::CriticalSection lock;
    std::vector<float> pending;
};

// ---------------------------------------------------------------- panel
class Panel : public juce::Component, private juce::Timer
{
public:
    explicit Panel (DragonflyProcessor& p) : proc (p)
    {
        using namespace Artwork;
        bg      = makeImage (backgroundData, backgroundWidth, backgroundHeight);
        knobImg = makeImage (knobData, knobWidth, knobHeight);
        qImg    = makeImage (questionData, questionWidth, questionHeight);
        sldImg  = makeImage (sliderData, sliderWidth, sliderHeight);
        tabOff  = makeImage (tab_offData, tab_offWidth, tab_offHeight);
        tabOn   = makeImage (tab_onData, tab_onWidth, tab_onHeight);

        for (int b = 0; b < NUM_BANKS; ++b) currentProgram[b] = DEFAULT_PRESET;
        bank = DEFAULT_BANK;

        setSize (W0, H0);
        auto& ps = proc.getParams();
        auto presetVal = [this] (int i) { return banks[bank].presets[currentProgram[bank]].params[i]; };
        auto changed   = [this] { about = false; dirty = true; quiet = 0; };

        for (auto& s : knobSpecs)
        {
            auto k = std::make_unique<KnobComp> (*ps[(size_t) s.param], s.param, s.fmt, knobImg, presetVal, changed);
            k->setTopLeftPosition (s.x, s.y);
            addAndMakeVisible (*k);
            knobs.push_back (std::move (k));
        }
        for (auto& s : sliderSpecs)
        {
            auto sl = std::make_unique<SliderComp> (*ps[(size_t) s.param], s, sldImg, changed);
            addAndMakeVisible (*sl);
            sliders.push_back (std::move (sl));
        }

        renderer = std::make_unique<SpecRenderer> ([sp = SafePointer<Panel> (this)] (juce::Image im)
        {
            juce::MessageManager::callAsync ([sp, im] { if (sp != nullptr) sp->setSpec (im); });
        });
        startTimerHz (15);
    }

    ~Panel() override { stopTimer(); renderer.reset(); }

    void paint (juce::Graphics& g) override
    {
        g.drawImageAt (bg, 0, 0);

        // bank tabs + presets
        g.setFont (juce::FontOptions (14.0f));
        for (int b = 0; b < NUM_BANKS; ++b)
        {
            g.drawImageAt (b == bank ? tabOn : tabOff, 320, 5 + 22 * b);
            g.setColour (juce::Colour::fromFloatRGBA (0.90f, 0.95f, 1.0f, b == bank ? 1.0f : 0.75f));
            g.drawText (banks[b].name, 320 + 6, 5 + 22 * b, 100 - 16, 22, juce::Justification::centredRight);
        }
        const int rowH = presetRowH();
        for (int p = 0; p < PRESETS_PER_BANK; ++p)
        {
            const bool sel = (p == currentProgram[bank]);
            if (sel)
            {
                g.setColour (juce::Colours::white.withAlpha (0.08f));
                g.fillRoundedRectangle (424.0f, (float) (5 + rowH * p), 161.0f, (float) rowH, 4.0f);
            }
            g.setColour (sel ? juce::Colour (200, 160, 100) : juce::Colour::fromFloatRGBA (0.90f, 0.95f, 1.0f, 0.8f));
            g.drawText (banks[bank].presets[p].name, 430, 5 + rowH * p, 155, rowH, juce::Justification::centredLeft);
        }

        g.drawImageAt (qImg, 635, 130);

        if (about)
        {
            juce::String t;
            t << "Dragonfly Hall Reverb is a free audio effect\nbased on Freeverb3 Hibiki.\n\n"
              << "Version: " << (int) MAJOR_VERSION << "." << (int) MINOR_VERSION << "." << (int) PATCH_VERSION
              << juce::String (VERSION_SUFFIX) << "   License: GPL 3+\n\n"
              << juce::String::fromUTF8 ("\xe2\x80\xa2") << " Michael Willis - Plugin Development\n"
              << juce::String::fromUTF8 ("\xe2\x80\xa2") << " Rob van den Berg - Plugin Development\n"
              << juce::String::fromUTF8 ("\xe2\x80\xa2") << " James Peters - Quality Assurance\n"
              << juce::String::fromUTF8 ("\xe2\x80\xa2") << " Chris Share - Technical Writer\n"
              << juce::String::fromUTF8 ("\xe2\x80\xa2") << " Teru Kamogashira - Freeverb3\n"
              << juce::String::fromUTF8 ("\xe2\x80\xa2") << " \"falkTX\" Coelho - Distrho Plugin Framework";
            g.setColour (juce::Colour (230, 230, 230));
            g.setFont (juce::FontOptions (15.0f));
            g.drawMultiLineText (t, DISP_X + 5, DISP_Y + 20, DISP_W - 10);
        }
        else
        {
            if (spec.isValid()) g.drawImageAt (spec, DISP_X, DISP_Y);
            g.setFont (juce::FontOptions (11.0f));
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            const char* fl[] = { "100", "1k", "10k" };
            const double ff[] = { 100.0, 1000.0, 10000.0 };
            for (int i = 0; i < 3; ++i)
            {
                const int y = DISP_Y + (int) ((DISP_H - 1) * (1.0 - std::log (ff[i] / 20.0) / std::log (1000.0)));
                g.drawText (fl[i], DISP_X + 3, y - 7, 30, 14, juce::Justification::centredLeft);
            }
            g.drawText (juce::String (specSeconds, 1) + " s", DISP_X + DISP_W - 50, DISP_Y + DISP_H - 16, 46, 14,
                        juce::Justification::centredRight);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pt = e.position.toInt();
        if (juce::Rectangle<int> (635, 130, 20, 20).contains (pt)) { about = ! about; repaint(); return; }
        if (juce::Rectangle<int> (320, 5, 100, 22 * NUM_BANKS).contains (pt))
        {
            const int b = (pt.y - 5) / 22;
            proc.setCurrentProgram (b * PRESETS_PER_BANK + currentProgram[b]);
            about = false;
        }
        else if (juce::Rectangle<int> (420, 5, 165, presetRowH() * PRESETS_PER_BANK).contains (pt))
        {
            const int p = (pt.y - 5) / presetRowH();
            proc.setCurrentProgram (bank * PRESETS_PER_BANK + p);
            about = false;
        }
        dirty = true; quiet = 0;
        syncProgram();
    }

    void setSpec (const juce::Image& im, double secs)
    {
        spec = im; specSeconds = secs;
        repaint (DISP_X, DISP_Y, DISP_W, DISP_H);
    }
    void setSpec (const juce::Image& im) { setSpec (im, specSecondsPending); }

private:
    int presetRowH() const { return juce::jmin (22, 100 / juce::jmax (1, (int) PRESETS_PER_BANK)); }

    void syncProgram()
    {
        const int prog = proc.getCurrentProgram();
        if (prog == lastProg) return;
        lastProg = prog;
        bank = prog / PRESETS_PER_BANK;
        currentProgram[bank] = prog % PRESETS_PER_BANK;
        repaint();
    }

    void timerCallback() override
    {
        syncProgram();
        if (dirty && ++quiet >= 3)
        {
            dirty = false; quiet = 0;
            std::vector<float> v;
            for (auto* p : proc.getParams()) v.push_back (p->get());
            specSecondsPending = juce::jlimit (1.5, 8.0, (double) v[paramDecay] * 1.5);
            renderer->request (std::move (v));
        }
    }

    DragonflyProcessor& proc;
    juce::Image bg, knobImg, qImg, sldImg, tabOff, tabOn, spec;
    std::vector<std::unique_ptr<KnobComp>> knobs;
    std::vector<std::unique_ptr<SliderComp>> sliders;
    std::unique_ptr<SpecRenderer> renderer;
    int bank = 0, lastProg = -1, quiet = 0;
    int currentProgram[NUM_BANKS];
    bool about = false, dirty = true;
    double specSeconds = 3.0, specSecondsPending = 3.0;
};

// --------------------------------------------------------------- editor
class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor (DragonflyProcessor& p) : juce::AudioProcessorEditor (p), panel (p)
    {
        addAndMakeVisible (panel);
        setResizable (true, true);
        setResizeLimits (460, 172, 1840, 690);
        getConstrainer()->setFixedAspectRatio ((double) W0 / (double) H0);
        setSize (W0, H0);
    }
    void resized() override
    {
        panel.setBounds (0, 0, W0, H0);
        panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) W0));
    }
private:
    Panel panel;
};
} // namespace DFUI
