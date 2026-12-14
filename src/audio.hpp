// The Pet's own sound: it plays its character's .wav files itself, with no helper media source.
// Sounds can overlap. Each sound goes to the stream, to the streamer, or both, by its reaction:
// - the stream: the Pet source itself (on the audio tracks, never monitored; its fader in OBS's
//   Audio Mixer)
// - the streamer: a private "ears" source the Pet keeps (OBS's audio monitoring, in no scene and on
//   no track, so the stream never gets it from OBS; its volume and mute follow the Pet's fader)
#pragma once

#include <obs-module.h>

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace obspet {

// A sound decoded to stereo float at OBS's sample rate: decoded once and shared by every clip of
// that file (load_wav).
struct Samples {
	std::vector<float> l, r;
};
// One pet's handle on a sound. The Mixer stops a sound by its clip, so each pet has clips of its
// own, even of the same file.
struct Clip {
	explicit Clip(std::shared_ptr<const Samples> s) : samples(std::move(s)), l(samples->l), r(samples->r) {}
	std::shared_ptr<const Samples> samples;
	const std::vector<float> &l, &r;
};
using ClipPtr = std::shared_ptr<const Clip>;

// A .wav file (PCM 8/16/24/32-bit or 32-bit float, any rate, mono or more channels) -> a new clip
// of it, or nullptr with `err` saying why. Any thread. The file is read only when no clip of it is
// held anywhere (preload_wavs holds them).
ClipPtr load_wav(const std::string &path, uint32_t rate, std::string &err);

// Reads and decodes these files on a thread of its own, so that the graphics thread doesn't when
// they first play: opening a file can take ~5 ms (Windows Defender looks at it first). The holder
// keeps them decoded; once it's dropped, they go too (unless a clip of them is still held).
struct WavKeep {
	std::vector<ClipPtr> clips;   // (that thread fills it)
};
std::shared_ptr<WavKeep> preload_wavs(std::vector<std::string> paths, uint32_t rate);
void stop_wav_loader();   // module unload

// Mixes whatever is playing and hands it to OBS in 10 ms blocks, on its own thread, all the time
// (silence between sounds keeps OBS's timing for the source steady).
class Mixer {
public:
	explicit Mixer(obs_source_t *source);
	~Mixer();
	void play(ClipPtr c);   // any thread
	void stop(const Clip *c);   // any thread: that clip, wherever it's playing, fades out over FADE samples
	void set_gain(float g) { gain_ = g; }   // any thread: everything it plays, times this
	uint32_t rate() const { return rate_; }

private:
	void loop();
	struct Voice {
		ClipPtr c;
		size_t pos = 0;
		int fade = -1;   // stopped: samples left of its fade-out (-1: playing)
	};
	static constexpr int FADE = 960;   // 20 ms at 48 kHz: no click
	obs_source_t *source_;
	uint32_t rate_ = 48000;
	std::mutex m_;
	std::condition_variable cv_;
	std::vector<Voice> voices_;
	bool stop_ = false;
	std::atomic<float> gain_{1.0f};
	std::thread thread_;
};

// The streamer's side (see the top). Created private and kept active; monitoring is set on the UI
// thread (pet-source.cpp).
void register_ears_source();
obs_source_t *create_ears(const char *pet_name);
void destroy_ears(obs_source_t *ears);

// OBS 32+ says when an Audio Output Capture (Desktop Audio) records the monitoring device: whatever
// the streamer hears, the stream then gets too, through that capture. (OBS 31 doesn't say.)
void watch_monitor_capture();     // module load
void unwatch_monitor_capture();   // module unload
bool monitor_reaches_stream();    // any thread: that capture is on and not muted
std::string monitor_capture_name();   // its name ("" when none)
std::string monitor_device_name();    // OBS's monitoring device ("Default" for the default one)

} // namespace obspet
