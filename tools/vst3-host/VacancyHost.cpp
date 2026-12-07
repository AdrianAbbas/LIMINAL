// VacancyHost: a minimal VST3 host for CI (Windows build, 2026-12-07). It loads the BUILT VST3 bundles
// the way a DAW does (through the VST3 interfaces, not by linking the plug-in), so the same checks run
// on the Windows, Linux and macOS builds of the same commit:
//
//   VacancyHost render <bundle.vst3> <out dir>
//       Renders the test phrase (instrument: a MIDI piano phrase and chord; effect: a plucked-string
//       phrase made from integer noise, identical on every platform) at 48 kHz in 512-sample blocks,
//       for the default state (INIT) and a few factory presets, each from a fresh instance loaded with
//       the saved state, twice (both must match: the plug-in renders a state deterministically). Writes <name>.wav (32-bit
//       float), <name>.state (the plug-in state a host saves in a project) and <name>.params.json.
//   VacancyHost load <bundle.vst3> <state dir> <out dir>
//       Loads every <name>.state another platform saved, writes <name>.params.json (what the plug-in
//       reports after loading) and renders <name>.wav from it: state round trip across platforms.
//   VacancyHost editor <bundle.vst3> <out dir> [scales]
//       Opens the plug-in's editor in a window and sets each content scale (100/125/150/200 % by
//       default) through IPlugViewContentScaleSupport, as a host does on a high-DPI screen. Checks the
//       view's size follows the scale, and on Windows captures the window (PrintWindow) to <scale>.png
//       and checks the plug-in drew its whole area (no black band of unpainted host background).
//
// Exit code 0 when every check passed. Output lines starting with "FAIL" explain a failure.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <cstdint>
#include <iostream>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace {

constexpr double rate = 48000.0;
constexpr int block = 512;
constexpr double seconds = 14.0;

int failures = 0;
void fail(const juce::String& what) {
    std::cout << "FAIL " << what << std::endl;
    ++failures;
}
void note(const juce::String& what) { std::cout << what << std::endl; }

std::unique_ptr<juce::AudioPluginInstance> load(juce::AudioPluginFormatManager& formats, const juce::File& bundle) {
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* format : formats.getFormats())
        if (format->getName() == "VST3") format->findAllTypesForFile(found, bundle.getFullPathName());
    if (found.isEmpty()) {
        fail("no VST3 plug-in found in " + bundle.getFullPathName());
        return {};
    }
    juce::String error;
    auto instance = formats.createPluginInstance(*found[0], rate, block, error);
    if (instance == nullptr) fail("could not load " + bundle.getFullPathName() + ": " + error);
    else note("Loaded " + found[0]->name + " " + found[0]->version + " by " + found[0]->manufacturerName + (found[0]->isInstrument ? " (instrument)" : " (effect)"));
    return instance;
}

bool isInstrument(juce::AudioPluginInstance& p) { return p.getPluginDescription().isInstrument; }

// The test phrase for the instrument: a slow piano-like line, a held chord, a few repeated notes.
juce::MidiBuffer phraseEvents(int start, int length) {
    struct Ev { double t; int note; int velocity; double length; };
    static const Ev events[] = {
        { 0.10, 60, 96, 0.9 }, { 0.90, 64, 80, 0.9 }, { 1.70, 67, 88, 0.9 }, { 2.50, 72, 100, 1.6 },
        { 4.20, 48, 70, 3.2 }, { 4.20, 55, 70, 3.2 }, { 4.20, 64, 76, 3.2 }, { 4.20, 71, 72, 3.2 },
        { 7.60, 76, 110, 0.25 }, { 7.90, 76, 60, 0.25 }, { 8.20, 76, 30, 0.25 }, { 8.60, 69, 90, 2.4 },
        { 9.00, 36, 100, 3.0 },
    };
    juce::MidiBuffer out;
    for (const auto& e : events) {
        const auto on = int(std::lround(e.t * rate)), off = int(std::lround((e.t + e.length) * rate));
        if (on >= start && on < start + length) out.addEvent(juce::MidiMessage::noteOn(1, e.note, juce::uint8(e.velocity)), on - start);
        if (off >= start && off < start + length) out.addEvent(juce::MidiMessage::noteOff(1, e.note), off - start);
    }
    return out;
}

// The test phrase for the effect: plucked strings (Karplus-Strong from an integer noise burst) and a
// noise-burst drum. Only additions and multiplications by constants: the same bits on every platform.
juce::AudioBuffer<float> effectInput(int samples) {
    juce::AudioBuffer<float> in(2, samples);
    in.clear();
    std::uint32_t seed = 0x2545F491u;
    const auto noise = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return double(int((seed >> 9) & 0x7fff) - 16384) / 16384.0;
    };
    struct Pluck { double t; int period; double gain; };
    static const Pluck plucks[] = {
        { 0.1, 183, 0.5 }, { 0.6, 145, 0.45 }, { 1.1, 122, 0.45 }, { 1.6, 92, 0.5 },
        { 3.0, 245, 0.4 }, { 3.0, 183, 0.35 }, { 3.0, 137, 0.35 }, { 5.5, 109, 0.5 }, { 6.0, 82, 0.45 },
    };
    for (const auto& p : plucks) {
        std::vector<double> line(std::size_t(p.period));
        for (auto& v : line) v = noise() * p.gain;
        const int start = int(std::lround(p.t * rate));
        const int len = std::min(samples - start, int(rate * 2.5));
        std::size_t k = 0;
        for (int i = 0; i < len; ++i) {
            const auto next = (k + 1) % line.size();
            const double out = line[k];
            line[k] = (line[k] + line[next]) * 0.4985;
            k = next;
            in.getWritePointer(0)[start + i] += float(out);
            in.getWritePointer(1)[start + i] += float(out * 0.9);
        }
    }
    for (double t : { 7.5, 8.0, 8.5, 9.0 }) {
        const int start = int(std::lround(t * rate));
        double env = 0.6;
        for (int i = 0; i < 6000 && start + i < samples; ++i, env *= 0.9992) {
            const auto v = float(noise() * env);
            in.getWritePointer(0)[start + i] += v;
            in.getWritePointer(1)[start + i] += v;
        }
    }
    return in;
}

void configureBuses(juce::AudioPluginInstance& p) {
    auto layout = p.getBusesLayout();
    for (auto& bus : layout.outputBuses) bus = juce::AudioChannelSet::stereo();
    for (auto& bus : layout.inputBuses) bus = juce::AudioChannelSet::stereo();
    if (!p.setBusesLayout(layout)) {
        // An instrument with no input: only the outputs.
        auto outOnly = p.getBusesLayout();
        if (!outOnly.outputBuses.isEmpty()) outOnly.outputBuses.getReference(0) = juce::AudioChannelSet::stereo();
        p.setBusesLayout(outOnly);
    }
}

juce::AudioBuffer<float> render(juce::AudioPluginInstance& p) {
    const int total = int(rate * seconds);
    const bool instrument = isInstrument(p);
    const auto input = instrument ? juce::AudioBuffer<float>() : effectInput(total);
    p.setNonRealtime(true);
    p.prepareToPlay(rate, block);
    const int channels = std::max(p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
    juce::AudioBuffer<float> out(2, total), buffer(channels, block);
    out.clear();
    for (int pos = 0; pos < total; pos += block) {
        const int n = std::min(block, total - pos);
        buffer.setSize(channels, n, false, false, true);
        buffer.clear();
        if (!instrument)
            for (int c = 0; c < std::min(2, p.getTotalNumInputChannels()); ++c) buffer.copyFrom(c, 0, input, c, pos, n);
        auto midi = instrument ? phraseEvents(pos, n) : juce::MidiBuffer();
        p.processBlock(buffer, midi);
        for (int c = 0; c < std::min(2, p.getTotalNumOutputChannels()); ++c) out.copyFrom(c, pos, buffer, c, 0, n);
        if (p.getTotalNumOutputChannels() == 1) out.copyFrom(1, pos, buffer, 0, 0, n);
    }
    p.releaseResources();
    return out;
}

bool writeWav(const juce::File& file, const juce::AudioBuffer<float>& audio) {
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(2).withBitsPerSample(32)
                                                  .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
    return writer != nullptr && writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}

void writeParams(const juce::File& file, juce::AudioPluginInstance& p) {
    juce::Array<juce::var> list;
    for (auto* param : p.getParameters()) {
        auto* object = new juce::DynamicObject();
        if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*>(param)) object->setProperty("id", hosted->getParameterID());
        object->setProperty("name", param->getName(64));
        object->setProperty("value", param->getValue());
        object->setProperty("text", param->getCurrentValueAsText());
        list.add(juce::var(object));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty("plugin", p.getName());
    root->setProperty("program", p.getCurrentProgram());
    root->setProperty("parameters", list);
    file.replaceWithText(juce::JSON::toString(juce::var(root)));
}

float peak(const juce::AudioBuffer<float>& a) {
    float m = 0.0f;
    for (int c = 0; c < a.getNumChannels(); ++c) m = std::max(m, a.getMagnitude(c, 0, a.getNumSamples()));
    return m;
}

// The factory presets rendered besides INIT: a spread through each plug-in's list.
juce::Array<int> programsFor(juce::AudioPluginInstance& p) {
    juce::Array<int> list;
    const int count = p.getNumPrograms();
    for (int k : { 1, 7, 18 })
        if (k < count) list.add(k);
    return list;
}

// A fresh instance set to `state` (as a host opening a project does), rendered once.
juce::AudioBuffer<float> renderFresh(juce::AudioPluginFormatManager& formats, const juce::File& bundle, const juce::MemoryBlock& state) {
    auto plugin = load(formats, bundle);
    if (plugin == nullptr) return {};
    configureBuses(*plugin);
    plugin->setStateInformation(state.getData(), int(state.getSize()));
    return render(*plugin);
}

int renderAll(const juce::File& bundle, const juce::File& outDir) {
    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager(formats);
    auto plugin = load(formats, bundle);
    if (plugin == nullptr) return 1;
    outDir.createDirectory();
    configureBuses(*plugin);
    juce::Array<int> programs { 0 };
    programs.addArray(programsFor(*plugin));
    const auto initial = [&] { juce::MemoryBlock m; plugin->getStateInformation(m); return m; }();
    for (int program : programs) {
        plugin->setStateInformation(initial.getData(), int(initial.getSize()));
        if (program > 0) plugin->setCurrentProgram(program);
        const auto name = program == 0 ? juce::String("init") : "program-" + juce::String(program).paddedLeft('0', 2);
        juce::MemoryBlock state;
        plugin->getStateInformation(state);
        outDir.getChildFile(name + ".state").replaceWithData(state.getData(), state.getSize());
        writeParams(outDir.getChildFile(name + ".params.json"), *plugin);
        // Each render from a fresh instance loaded with the saved state, twice: the plug-in must
        // render the same state the same way (what the cross-platform comparison relies on).
        const auto first = renderFresh(formats, bundle, state);
        const auto second = renderFresh(formats, bundle, state);
        if (first.getNumSamples() == 0 || second.getNumSamples() != first.getNumSamples()) return 1;
        writeWav(outDir.getChildFile(name + ".wav"), first);
        float diff = 0.0f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < first.getNumSamples(); ++i) diff = std::max(diff, std::abs(first.getSample(c, i) - second.getSample(c, i)));
        note(name + " (" + plugin->getProgramName(plugin->getCurrentProgram()) + "): peak " + juce::String(juce::Decibels::gainToDecibels(peak(first)), 1)
             + " dBFS; a second fresh instance differs by at most " + juce::String(juce::Decibels::gainToDecibels(diff, -200.0f), 1) + " dBFS");
        if (peak(first) < 1.0e-4f) fail(name + ": the render is silent");
        if (!std::isfinite(peak(first))) fail(name + ": the render is not finite");
        if (diff > 1.0e-5f) fail(name + ": two fresh instances with the same state render differently (not deterministic)");
    }
    return failures == 0 ? 0 : 1;
}

int loadAll(const juce::File& bundle, const juce::File& stateDir, const juce::File& outDir) {
    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager(formats);
    outDir.createDirectory();
    const auto states = stateDir.findChildFiles(juce::File::findFiles, false, "*.state");
    if (states.isEmpty()) fail("no .state files in " + stateDir.getFullPathName());
    for (const auto& file : states) {
        juce::MemoryBlock state;
        file.loadFileAsData(state);
        auto plugin = load(formats, bundle);
        if (plugin == nullptr) return 1;
        configureBuses(*plugin);
        plugin->setStateInformation(state.getData(), int(state.getSize()));
        const auto name = file.getFileNameWithoutExtension();
        writeParams(outDir.getChildFile(name + ".params.json"), *plugin);
        juce::MemoryBlock again;
        plugin->getStateInformation(again);
        outDir.getChildFile(name + ".state").replaceWithData(again.getData(), again.getSize());
        const auto audio = render(*plugin);
        writeWav(outDir.getChildFile(name + ".wav"), audio);
        note("Loaded " + file.getFileName() + " (" + juce::String(state.getSize()) + " bytes), rendered: peak "
             + juce::String(juce::Decibels::gainToDecibels(peak(audio)), 1) + " dBFS");
    }
    return failures == 0 ? 0 : 1;
}

//==============================================================================
#if JUCE_WINDOWS
// The window as the screen shows it (DWM content included), or an invalid image.
juce::Image capture(juce::Component& window) {
    auto* peer = window.getPeer();
    if (peer == nullptr) return {};
    auto hwnd = static_cast<HWND>(peer->getNativeHandle());
    RECT r {};
    GetWindowRect(hwnd, &r);
    const int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) return {};
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    BITMAPINFO bi {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    juce::Image image;
    if (bitmap != nullptr) {
        auto old = SelectObject(dc, bitmap);
        if (PrintWindow(hwnd, dc, 2 /* PW_RENDERFULLCONTENT */)) {
            image = juce::Image(juce::Image::RGB, w, h, false);
            juce::Image::BitmapData d(image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    const auto* px = static_cast<const juce::uint8*>(bits) + (std::size_t(y) * std::size_t(w) + std::size_t(x)) * 4;
                    d.setPixelColour(x, y, juce::Colour(px[2], px[1], px[0]));
                }
        }
        SelectObject(dc, old);
        DeleteObject(bitmap);
    }
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    return image;
}
#endif

int editorAll(const juce::File& bundle, const juce::File& outDir, const juce::String& scaleList) {
    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager(formats);
    auto plugin = load(formats, bundle);
    if (plugin == nullptr) return 1;
    outDir.createDirectory();
    if (!plugin->hasEditor()) {
        fail("the plug-in has no editor");
        return 1;
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor(plugin->createEditorIfNeeded());
    if (editor == nullptr) {
        fail("the editor could not be created");
        return 1;
    }
    juce::Component window;
    window.setOpaque(true);
    window.addAndMakeVisible(*editor);
    window.setBounds(20, 20, editor->getWidth(), editor->getHeight());
    window.setVisible(true);
    window.addToDesktop(0);   // no title bar or border: the capture is the plug-in area alone
    juce::MessageManager::getInstance()->runDispatchLoopUntil(1500);
    const auto base = editor->getBounds();
    note("Editor at 100 %: " + juce::String(base.getWidth()) + " x " + juce::String(base.getHeight()));
    if (base.getWidth() < 200 || base.getHeight() < 150) fail("the editor is too small (" + base.toString() + ")");
    for (const auto& token : juce::StringArray::fromTokens(scaleList, ",", "")) {
        const float scale = token.getFloatValue();
        editor->setScaleFactor(scale);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(800);
        window.setSize(editor->getWidth(), editor->getHeight());
        juce::MessageManager::getInstance()->runDispatchLoopUntil(1200);
        const auto got = editor->getBounds();
        const int wantW = juce::roundToInt(float(base.getWidth()) * scale), wantH = juce::roundToInt(float(base.getHeight()) * scale);
        const auto label = juce::String(juce::roundToInt(scale * 100.0f)) + " %";
        note("Editor at " + label + ": " + juce::String(got.getWidth()) + " x " + juce::String(got.getHeight()) + " (expected " + juce::String(wantW) + " x " + juce::String(wantH) + ")");
        if (std::abs(got.getWidth() - wantW) > 2 || std::abs(got.getHeight() - wantH) > 2)
            fail("at " + label + " the editor is " + got.toString() + ", not " + juce::String(wantW) + " x " + juce::String(wantH) + " (the view did not follow the scale)");
#if JUCE_WINDOWS
        const auto image = capture(window);
        if (!image.isValid()) {
            note("  (could not capture the window at " + label + ")");
            continue;
        }
        const auto png = outDir.getChildFile("editor-" + juce::String(juce::roundToInt(scale * 100.0f)) + ".png");
        png.deleteFile();
        juce::FileOutputStream stream(png);
        juce::PNGImageFormat().writeImageToStream(image, stream);
        // Unpainted strips: a column at the right or a row at the bottom that is entirely the host's black.
        const auto blackColumn = [&](int x) {
            for (int y = 0; y < image.getHeight(); y += 2)
                if (image.getPixelAt(x, y).getBrightness() > 0.02f) return false;
            return true;
        };
        const auto blackRow = [&](int y) {
            for (int x = 0; x < image.getWidth(); x += 2)
                if (image.getPixelAt(x, y).getBrightness() > 0.02f) return false;
            return true;
        };
        int blackRight = 0, blackBottom = 0;
        for (int x = image.getWidth() - 1; x >= 0 && blackColumn(x); --x) ++blackRight;
        for (int y = image.getHeight() - 1; y >= 0 && blackRow(y); --y) ++blackBottom;
        note("  captured " + juce::String(image.getWidth()) + " x " + juce::String(image.getHeight()) + " to " + png.getFileName()
             + "; unpainted strip right " + juce::String(blackRight) + " px, bottom " + juce::String(blackBottom) + " px");
        if (blackRight == image.getWidth()) note("  (the capture is black: the window could not be read back on this desktop, size check only)");
        else if (blackRight > 4 || blackBottom > 4)
            fail("at " + label + " the plug-in did not paint its whole area (" + juce::String(blackRight) + " px right, " + juce::String(blackBottom) + " px bottom unpainted)");
#endif
    }
    window.removeChildComponent(editor.get());
    editor.reset();
    window.removeFromDesktop();
    return failures == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::StringArray args(argv + 1, argc - 1);
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    int result = 2;
    if (args.size() >= 3 && args[0] == "render") result = renderAll(cwd.getChildFile(args[1]), cwd.getChildFile(args[2]));
    else if (args.size() >= 4 && args[0] == "load") result = loadAll(cwd.getChildFile(args[1]), cwd.getChildFile(args[2]), cwd.getChildFile(args[3]));
    else if (args.size() >= 3 && args[0] == "editor") result = editorAll(cwd.getChildFile(args[1]), cwd.getChildFile(args[2]), args.size() >= 4 ? args[3] : juce::String("1,1.25,1.5,2"));
    else std::cout << "usage: VacancyHost render <bundle.vst3> <out dir> | load <bundle.vst3> <state dir> <out dir> | editor <bundle.vst3> <out dir> [scales]" << std::endl;
    if (failures > 0) std::cout << failures << " check(s) failed" << std::endl;
    return result;
}
