#include "HydraProcessor.h"

#include <cmath>
#include <cstdlib>

#include "HydraEditor.h"
#include "Style.h"

namespace {
constexpr int kStateVersion = 1;

using FlashBlocks = std::vector<hydra::Machine::Config::FlashBlock>;

// The patch memory as child nodes, gzip'd, the way the project state keeps it.
void appendFlash(juce::ValueTree& parent, const FlashBlocks& flash) {
    for (const auto& block : flash) {
        juce::MemoryOutputStream compressed;
        {
            juce::GZIPCompressorOutputStream gzip(compressed, 9);
            gzip.write(block.bytes.data(), block.bytes.size());
        }
        juce::ValueTree child("flash");
        child.setProperty("offset", static_cast<juce::int64>(block.offset), nullptr);
        child.setProperty("size", static_cast<juce::int64>(block.bytes.size()), nullptr);
        child.setProperty("data", compressed.getMemoryBlock().toBase64Encoding(), nullptr);
        parent.appendChild(child, nullptr);
    }
}

FlashBlocks readFlash(const juce::ValueTree& parent) {
    FlashBlocks flash;
    for (const auto& child : parent) {
        if (!child.hasType("flash"))
            continue;
        juce::MemoryBlock compressed;
        if (!compressed.fromBase64Encoding(child.getProperty("data").toString()))
            continue;
        juce::MemoryInputStream input(compressed, false);
        juce::GZIPDecompressorInputStream gzip(input);
        hydra::Machine::Config::FlashBlock block;
        block.offset = static_cast<std::uint32_t>(static_cast<juce::int64>(child.getProperty("offset")));
        block.bytes.resize(static_cast<std::size_t>(static_cast<juce::int64>(child.getProperty("size"))));
        if (gzip.read(block.bytes.data(), static_cast<int>(block.bytes.size())) != static_cast<int>(block.bytes.size()))
            continue;
        flash.push_back(std::move(block));
    }
    return flash;
}

juce::PropertiesFile::Options settingsOptions() {
    juce::PropertiesFile::Options options;
    options.applicationName = "hydrasynth";
#if JUCE_LINUX
    options.folderName = ".config/byte/hydrasynth";  // relative to the home directory
#else
    options.folderName = "byte/hydrasynth";  // Windows: %APPDATA%
#endif
    options.filenameSuffix = "settings";
    options.osxLibrarySubFolder = "Application Support";
    return options;
}

// System settings for a fresh instrument: program change reception on, so the
// host's program changes select patches, and parameter reception by CC, for the
// host's automation and the RANDOM button.
std::map<std::pair<int, int>, std::int16_t> initialSystemSettings() { return {{{5, 1}, 2}, {{5, 7}, 1}, {{3, 0}, 3}}; }
}  // namespace

HydraProcessor::HydraProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
    settings_.setStorageParameters(settingsOptions());
    style::setDark(darkTheme());
    for (std::size_t i = 0; i < ccmap::kEntries.size(); ++i) {
        const auto& entry = ccmap::kEntries[i];
        auto* parameter = new juce::AudioParameterInt(juce::ParameterID{"cc" + juce::String(entry.cc), 1},
                                                      juce::String(entry.name) + " (CC " + juce::String(entry.cc) + ")", 0, 127, 0);
        ccParameters_[i] = parameter;
        addParameter(parameter);
        parameter->addListener(this);
    }
    outputGain_ = new juce::AudioParameterFloat(juce::ParameterID{"outputGainDb", 1}, "Output Gain",
                                                juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
                                                juce::AudioParameterFloatAttributes().withLabel("dB"));
    addParameter(outputGain_);
    panelBase_ = static_cast<int>(ccmap::kEntries.size()) + 1;
    const char* const knobNames[] = {"Panel Cutoff", "Panel Resonance", "Panel Drive/Morph"};
    for (std::size_t i = 0; i < panelKnobs_.size(); ++i) {
        panelKnobs_[i] = new juce::AudioParameterFloat(juce::ParameterID{"panelKnob" + juce::String(i), 1}, knobNames[i], 0.0f, 1.0f, 0.5f);
        addParameter(panelKnobs_[i]);
        panelKnobs_[i]->addListener(this);
    }
    const char* const arpNames[] = {"Panel Arp Mode", "Panel Arp Octave", "Panel Arp Division", "Panel Arp Swing"};
    for (std::size_t i = 0; i < panelArps_.size(); ++i) {
        panelArps_[i] = new juce::AudioParameterInt(juce::ParameterID{"panelArp" + juce::String(i), 1}, arpNames[i], 0,
                                                    hydra::FrontPanel::kArpPositions[i] - 1, 0);
        addParameter(panelArps_[i]);
        panelArps_[i]->addListener(this);
    }
}

HydraProcessor::~HydraProcessor() {
    stopTimer();
    if (libraryFile().existsAsFile())  // keep edits made on the synth; never create it from a blank instance
        saveLibrary();
    const std::lock_guard life(lifeMutex_);
    std::unique_ptr<hydra::Emulator> emulator;
    {
        const juce::SpinLock::ScopedLockType lock(emulatorLock_);
        emulator = std::move(emulator_);
    }
}

bool HydraProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

juce::File HydraProcessor::firmwareFile() const {
    auto& self = const_cast<HydraProcessor&>(*this);
    // The remembered path (global setting, then the one saved in the project),
    // as long as the file is still there.
    for (const juce::String& path : {self.settings_.getUserSettings()->getValue("firmware"), rememberedFirmware_})
        if (path.isNotEmpty() && juce::File(path).existsAsFile())
            return juce::File(path);
    if (const char* fromEnvironment = std::getenv("HYDRA_FIRMWARE"))
        return juce::File(juce::String(fromEnvironment));
    // Else the first .dat in the usual places.
    using Location = juce::File::SpecialLocationType;
    const juce::File folders[] = {
        juce::File::getSpecialLocation(Location::userDocumentsDirectory).getChildFile("hydrasynth"),
        juce::File::getSpecialLocation(Location::userApplicationDataDirectory).getChildFile("byte").getChildFile("hydrasynth"),
        juce::File::getSpecialLocation(Location::userDocumentsDirectory),
        juce::File::getSpecialLocation(Location::userDesktopDirectory),
        juce::File::getSpecialLocation(Location::userHomeDirectory).getChildFile("Downloads"),
        juce::File::getSpecialLocation(Location::currentApplicationFile).getParentDirectory(),
    };
    for (const juce::File& folder : folders) {
        const auto found = folder.findChildFiles(juce::File::findFiles, false, "*.dat");
        for (const juce::File& file : found)
            if (file.getSize() > 1000000 || folder == folders[0])
                return file;
    }
    return {};
}

void HydraProcessor::setFirmwareFile(const juce::File& file) {
    const std::lock_guard life(lifeMutex_);
    rememberedFirmware_ = file.getFullPathName();
    settings_.getUserSettings()->setValue("firmware", file.getFullPathName());
    settings_.saveIfNeeded();
    std::vector<hydra::Machine::Config::FlashBlock> flash;
    if (emulator_ && emulator_->state() == hydra::Emulator::State::Running)
        flash = emulator_->captureFlash();
    restartEmulator(flash.empty() ? pendingFlash_ : std::move(flash));
}

juce::File HydraProcessor::startupBank() const {
    auto& self = const_cast<HydraProcessor&>(*this);
    const juce::String stored = self.settings_.getUserSettings()->getValue("startupBank");
    if (stored.isNotEmpty() && juce::File(stored).existsAsFile())
        return juce::File(stored);
    const juce::File fallback = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                    .getChildFile("hydrasynth").getChildFile("Hydrasynth_Single_Bank_SE.hydra");
    return fallback.existsAsFile() ? fallback : juce::File();
}

void HydraProcessor::setStartupBank(const juce::File& file) {
    settings_.getUserSettings()->setValue("startupBank", file.getFullPathName());
    settings_.saveIfNeeded();
}

// The patch library: the instrument's patch memory, kept in a file so that a new
// instance starts with the same patches without uploading a bank again.
juce::File HydraProcessor::libraryFile() const {
    return settingsOptions().getDefaultFile().getSiblingFile("library.flash");
}

void HydraProcessor::saveLibrary() {
    const std::lock_guard life(lifeMutex_);
    if (!emulator_ || emulator_->state() != hydra::Emulator::State::Running || emulator_->uploading())
        return;
    const auto flash = emulator_->captureFlash();
    if (flash.empty())
        return;
    juce::ValueTree tree("library");
    appendFlash(tree, flash);
    if (const auto xml = tree.createXml()) {
        const juce::File file = libraryFile();
        file.getParentDirectory().createDirectory();
        const juce::TemporaryFile temporary(file);
        if (xml->writeTo(temporary.getFile()))
            temporary.overwriteTargetFileWithTemporary();
    }
}

void HydraProcessor::resetLibrary() {
    libraryFile().deleteFile();
    restartEmulator({});
}

void HydraProcessor::timerCallback() {
    if (librarySavePending_) {  // after patches were sent: save once they are in
        const std::lock_guard life(lifeMutex_);
        if (emulator_ && emulator_->state() == hydra::Emulator::State::Running && !emulator_->uploading()) {
            if (++librarySaveWait_ >= 8) {  // 4 s: the firmware finishes storing the last patches
                librarySavePending_ = false;
                librarySaveWait_ = 0;
                saveLibrary();
            }
        } else {
            librarySaveWait_ = 0;
        }
    }
    // Waits for the instrument to run, then sends the startup bank to bank A.
    if (!startupPending_) {
        if (!librarySavePending_)
            stopTimer();
        return;
    }
    const std::lock_guard life(lifeMutex_);
    if (!emulator_ || emulator_->state() == hydra::Emulator::State::Failed) {
        startupPending_ = false;
        return;
    }
    if (emulator_->state() != hydra::Emulator::State::Running || emulator_->uploading())
        return;
    startupPending_ = false;
    if (const juce::File bank = startupBank(); bank != juce::File())
        loadBank(bank, 0);
}

void HydraProcessor::restartEmulator(std::vector<hydra::Machine::Config::FlashBlock> flash) {
    const std::lock_guard life(lifeMutex_);
    if (flash.empty()) {  // a fresh instance starts from the saved patch library
        if (const auto xml = juce::parseXML(libraryFile()))
            flash = readFlash(juce::ValueTree::fromXml(*xml));
    }
    pendingFlash_ = flash;
    startupPending_ = flash.empty() && startupBank() != juce::File();
    if (startupPending_)
        startTimer(500);
    hydra::Emulator::Config config;
    config.firmwarePath = firmwareFile().getFullPathName().toStdString();
    config.flash = std::move(flash);
    config.systemSettings = initialSystemSettings();
    config.targetFill = targetFill();
    auto next = std::make_unique<hydra::Emulator>();
    next->start(config);  // without a firmware file it fails, with a status saying so
    std::unique_ptr<hydra::Emulator> previous;
    {
        const juce::SpinLock::ScopedLockType lock(emulatorLock_);
        previous = std::move(emulator_);
        emulator_ = std::move(next);
    }
    previous.reset();  // stops its threads, outside the lock
}

void HydraProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    ratio_ = hydra::Emulator::kSampleRate / sampleRate;
    for (auto& resampler : resamplers_)
        resampler.reset();
    const auto capacity = static_cast<std::size_t>(std::ceil(4 * samplesPerBlock * ratio_) + 64);
    for (auto& fifo : fifo_)
        fifo.assign(capacity, 0.0f);
    fifoCount_ = 0;
    scratchLeft_.assign(capacity, 0.0f);
    scratchRight_.assign(capacity, 0.0f);
    blockSize_ = samplesPerBlock;
    {
        const std::lock_guard life(lifeMutex_);
        if (!started_) {
            started_ = true;
            restartEmulator(pendingFlash_);
        }
    }
    applyLatency();
}

int HydraProcessor::latencyChoice() const {
    if (const char* forced = std::getenv("HYDRA_LATENCY"))  // for tests: 0-3
        return juce::jlimit(0, static_cast<int>(kLatencyFrames.size()) - 1, std::atoi(forced));
    auto& self = const_cast<HydraProcessor&>(*this);
    return juce::jlimit(0, static_cast<int>(kLatencyFrames.size()) - 1, self.settings_.getUserSettings()->getIntValue("latency", 1));
}

bool HydraProcessor::darkTheme() const {
    auto& self = const_cast<HydraProcessor&>(*this);
    return self.settings_.getUserSettings()->getBoolValue("darkTheme", false);
}

void HydraProcessor::setDarkTheme(bool dark) {
    const std::lock_guard life(lifeMutex_);
    settings_.getUserSettings()->setValue("darkTheme", dark);
    settings_.saveIfNeeded();
}

bool HydraProcessor::browserVisible() const {
    auto& self = const_cast<HydraProcessor&>(*this);
    return self.settings_.getUserSettings()->getBoolValue("browserVisible", false);
}

void HydraProcessor::setBrowserVisible(bool visible) {
    const std::lock_guard life(lifeMutex_);
    settings_.getUserSettings()->setValue("browserVisible", visible);
    settings_.saveIfNeeded();
}

void HydraProcessor::setLatencyChoice(int choice) {
    {
        const std::lock_guard life(lifeMutex_);
        settings_.getUserSettings()->setValue("latency", choice);
        settings_.saveIfNeeded();
    }
    applyLatency();
}

std::size_t HydraProcessor::targetFill() const {
    const int block = static_cast<int>(std::ceil(blockSize_ * ratio_));
    return static_cast<std::size_t>(std::max(kLatencyFrames[static_cast<std::size_t>(latencyChoice())], block + 128));
}

void HydraProcessor::applyLatency() {
    const std::size_t fill = targetFill();
    {
        const std::lock_guard life(lifeMutex_);
        if (emulator_)
            emulator_->setTargetFill(fill);
    }
    setLatencySamples(static_cast<int>(std::lround(static_cast<double>(fill) / ratio_)));
}

void HydraProcessor::parameterValueChanged(int index, float) {
    if (!restoringState_) {
        const int p = index - panelBase_;
        if (p >= 0 && p < 3)
            panelInput({hydra::Emulator::PanelInput::Kind::Knob, p, 0, panelKnobs_[static_cast<std::size_t>(p)]->get()});
        else if (p >= 3 && p < 7)
            panelInput({hydra::Emulator::PanelInput::Kind::ArpSwitch, p - 3, panelArps_[static_cast<std::size_t>(p - 3)]->get(), 0});
    }
    if (!restoringState_ && index >= 0 && static_cast<std::size_t>(index) < ccDirty_.size())
        ccDirty_[static_cast<std::size_t>(index)] = true;
}

void HydraProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const juce::SpinLock::ScopedTryLockType lock(emulatorLock_);
    if (!lock.isLocked() || !emulator_)
        return;
    hydra::Emulator& emulator = *emulator_;

    sendHostClock(emulator, buffer.getNumSamples());
    for (const auto metadata : midi) {
        const juce::MidiMessage message = metadata.getMessage();
        emulator.sendMidi(message.getRawData(), static_cast<std::size_t>(message.getRawDataSize()));
    }
    for (std::size_t i = 0; i < ccParameters_.size(); ++i)
        if (ccDirty_[i].exchange(false)) {
            const std::uint8_t cc[3] = {0xB0, ccmap::kEntries[i].cc, static_cast<std::uint8_t>(ccParameters_[i]->get())};
            emulator.sendMidi(cc, 3);
        }

    pullAudio(buffer, emulator);
    buffer.applyGain(juce::Decibels::decibelsToGain(outputGain_->get()));
}

// Follows the host transport: MIDI Start/Stop, and 24 clock ticks per beat at the
// host's tempo. While the host is stopped no clock is sent, and the synth (set to
// Auto) falls back to its own tempo.
void HydraProcessor::sendHostClock(hydra::Emulator& emulator, int frames) {
    const auto head = getPlayHead();
    const auto position = head ? head->getPosition() : juce::Optional<juce::AudioPlayHead::PositionInfo>();
    const bool playing = position && position->getIsPlaying() && position->getBpm() && position->getPpqPosition();
    if (!playing) {
        if (clockRunning_) {
            const std::uint8_t stop = 0xFC;
            emulator.sendMidi(&stop, 1);
            clockRunning_ = false;
        }
        return;
    }
    const double bpm = *position->getBpm(), ppq = *position->getPpqPosition();
    const double endPpq = ppq + frames * bpm / 60.0 / getSampleRate();
    if (!clockRunning_) {
        const std::uint8_t start = 0xFA;  // Start from the top, else Continue
        const std::uint8_t cont = 0xFB;
        emulator.sendMidi(ppq < 0.01 ? &start : &cont, 1);
        clockRunning_ = true;
        nextTick_ = std::ceil(ppq * 24.0);
    }
    if (std::abs(nextTick_ - ppq * 24.0) > 48.0)  // the host jumped
        nextTick_ = std::ceil(ppq * 24.0);
    while (nextTick_ < endPpq * 24.0) {
        if (nextTick_ >= ppq * 24.0) {
            const std::uint8_t tick = 0xF8;
            emulator.sendMidi(&tick, 1);
        }
        nextTick_ += 1.0;
    }
}

void HydraProcessor::pullAudio(juce::AudioBuffer<float>& buffer, hydra::Emulator& emulator) {
    const int frames = buffer.getNumSamples();
    float* left = buffer.getWritePointer(0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : scratchRight_.data();
    if (std::abs(ratio_ - 1.0) < 1e-9) {  // 44.1 kHz host: no resampling
        emulator.readAudio(left, right, static_cast<std::size_t>(frames));
        return;
    }
    const int needed = static_cast<int>(std::ceil(frames * ratio_)) + 2;
    if (needed > static_cast<int>(fifo_[0].size()))
        return;  // a block far larger than announced: skip rather than allocate here
    if (fifoCount_ < needed) {
        emulator.readAudio(fifo_[0].data() + fifoCount_, fifo_[1].data() + fifoCount_,
                           static_cast<std::size_t>(needed - fifoCount_));
        fifoCount_ = needed;
    }
    const int used = resamplers_[0].process(ratio_, fifo_[0].data(), left, frames);
    resamplers_[1].process(ratio_, fifo_[1].data(), right, frames);
    const int remaining = std::max(0, fifoCount_ - used);
    for (auto& fifo : fifo_)
        std::memmove(fifo.data(), fifo.data() + used, static_cast<std::size_t>(remaining) * sizeof(float));
    fifoCount_ = remaining;
}

void HydraProcessor::getStateInformation(juce::MemoryBlock& destData) {
    juce::ValueTree state("byte_hydrasynth");
    state.setProperty("version", kStateVersion, nullptr);
    for (std::size_t i = 0; i < ccParameters_.size(); ++i)
        state.setProperty("cc" + juce::String(ccmap::kEntries[i].cc), ccParameters_[i]->get(), nullptr);
    state.setProperty("outputGainDb", outputGain_->get(), nullptr);

    const std::lock_guard life(lifeMutex_);
    state.setProperty("firmware", rememberedFirmware_, nullptr);
    std::vector<hydra::Machine::Config::FlashBlock> flash;
    if (emulator_ && emulator_->state() == hydra::Emulator::State::Running)
        flash = emulator_->captureFlash();
    if (flash.empty())
        flash = pendingFlash_;
    appendFlash(state, flash);
    if (const auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void HydraProcessor::setStateInformation(const void* data, int sizeInBytes) {
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml)
        return;
    const juce::ValueTree state = juce::ValueTree::fromXml(*xml);
    if (!state.hasType("byte_hydrasynth"))
        return;

    restoringState_ = true;
    for (std::size_t i = 0; i < ccParameters_.size(); ++i) {
        const juce::var value = state.getProperty("cc" + juce::String(ccmap::kEntries[i].cc));
        if (!value.isVoid())
            *ccParameters_[i] = static_cast<int>(value);
    }
    if (const juce::var gain = state.getProperty("outputGainDb"); !gain.isVoid())
        *outputGain_ = static_cast<float>(gain);
    restoringState_ = false;
    rememberedFirmware_ = state.getProperty("firmware").toString();

    FlashBlocks flash = readFlash(state);
    const std::lock_guard life(lifeMutex_);
    if (started_)
        restartEmulator(std::move(flash));
    else
        pendingFlash_ = std::move(flash);
}

juce::String HydraProcessor::statusText() const {
    const std::lock_guard life(lifeMutex_);
    if (!emulator_)
        return "not started";
    const hydra::Emulator& emulator = *emulator_;
    if (emulator.uploading()) {
        const auto [done, total] = emulator.uploadProgress();
        return "loading patches: " + juce::String(static_cast<int>(done)) + " of " + juce::String(static_cast<int>(total));
    }
    return juce::String(emulator.status()) + " | latency " +
           juce::String(1000.0 * static_cast<double>(emulator.targetFill()) / hydra::Emulator::kSampleRate, 1) +
           " ms | underruns " + juce::String(static_cast<juce::int64>(emulator.underruns()));
}

juce::String HydraProcessor::loadBank(const juce::File& file, int bank) {
    std::vector<hydra::Patch> patches;
    try {
        patches = hydra::loadPatches(file.getFullPathName().toStdString());
    } catch (const std::exception& e) {
        return "Cannot read " + file.getFileName() + ": " + e.what();
    }
    if (patches.empty())
        return file.getFileName() + " contains no patches";
    const std::lock_guard life(lifeMutex_);
    if (!emulator_ || !emulator_->uploadPatches(std::move(patches), bank))
        return "The instrument is not ready (still starting, or already receiving patches)";
    librarySavePending_ = true;
    startTimer(500);
    return {};
}

bool HydraProcessor::readPatches(hydra::Emulator::Patches& out, std::uint64_t& generation) const {
    const std::lock_guard life(lifeMutex_);
    return emulator_ && emulator_->readPatches(out, generation);
}

void HydraProcessor::selectPatch(int bank, int slot) {
    const std::lock_guard life(lifeMutex_);
    if (emulator_)
        emulator_->selectPatch(bank, slot);
}

void HydraProcessor::sendControl(std::vector<std::uint8_t> bytes) {
    const std::lock_guard life(lifeMutex_);
    if (emulator_)
        emulator_->queueMidi(std::move(bytes));
}

void HydraProcessor::panelInput(const hydra::Emulator::PanelInput& input) {
    const std::lock_guard life(lifeMutex_);
    if (emulator_)
        emulator_->panelInput(input);
}

bool HydraProcessor::readPanel(hydra::FrontPanel::Lights& out, std::uint64_t& generation) const {
    const std::lock_guard life(lifeMutex_);
    return emulator_ && emulator_->readPanel(out, generation);
}

juce::AudioProcessorEditor* HydraProcessor::createEditor() { return new HydraEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HydraProcessor(); }
