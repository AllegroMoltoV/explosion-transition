// SPDX-License-Identifier: GPL-2.0-only
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <obs-module.h>
#include <util/platform.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("explosion-transition", "en-US")

namespace {
constexpr int width = 640, height = 360, frames = 90, duration = 3;
constexpr size_t stride = width * height * 4;

bool load(const char *name, size_t count, std::vector<uint8_t> &dest)
{
	char *path = obs_module_file(name);
	FILE *file = path ? os_fopen(path, "rb") : nullptr;
	bfree(path);
	if (!file)
		return false;
	dest.resize(count);
	bool ok = fread(dest.data(), 1, count, file) == count && fgetc(file) == EOF && !ferror(file);
	fclose(file);
	return ok;
}

struct Assets {
	std::vector<uint8_t> layers;
	bool valid = load("explosion.rgba", frames *stride, layers);
};

std::shared_ptr<Assets> acquire()
{
	static std::mutex mutex;
	static std::weak_ptr<Assets> cache;
	std::lock_guard<std::mutex> lock(mutex);
	auto p = cache.lock();
	if (!p) {
		p = std::make_shared<Assets>();
		if (p->valid)
			cache = p;
	}
	return p;
}

enum Monitoring { Off = 0, MonitorOnly = 1, MonitorAndOutput = 2 };

void setMonitoring(obs_source_t *sound, bool enabled)
{
#if LIBOBS_API_MAJOR_VER >= 33
	obs_source_set_monitoring_enabled(sound, enabled);
#else
#ifdef _WIN32
	// The pinned SDK predates OBS 33's separate monitoring switch.
	using Setter = void (*)(obs_source_t *, bool);
	static const auto set = reinterpret_cast<Setter>(
		reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"obs.dll"), "obs_source_set_monitoring_enabled")));
	if (set) {
		set(sound, enabled);
		return;
	}
#endif
	const auto type = enabled ? OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT : OBS_MONITORING_TYPE_NONE;
	if (obs_source_get_monitoring_type(sound) != type)
		obs_source_set_monitoring_type(sound, type);
#endif
}

struct Transition {
	obs_source_t *source;
	std::shared_ptr<Assets> assets = acquire();
	gs_effect_t *effect = nullptr;
	gs_texture_t *layer = nullptr;
	int last = -1;
	std::atomic<bool> shake{true};
	std::atomic<bool> output{true};
	obs_source_t *sound = nullptr;
	std::atomic<bool> active{false};

	explicit Transition(obs_source_t *s) : source(s)
	{
		obs_transition_enable_fixed(s, true, duration * 1000);
		char *wav = obs_module_file("overload.wav");
		if (wav && os_file_exists(wav) && obs_get_source_output_flags("ffmpeg_source")) {
			obs_data_t *settings = obs_data_create();
			obs_data_set_string(settings, "local_file", wav);
			obs_data_set_bool(settings, "is_local_file", true);
			obs_data_set_bool(settings, "is_stinger", true);
			obs_data_set_bool(settings, "looping", false);
			obs_data_set_bool(settings, "restart_on_activate", true);
			sound = obs_source_create_private("ffmpeg_source", "Explosion audio", settings);
			obs_data_release(settings);
		}
		bfree(wav);
		if (!sound)
			blog(LOG_WARNING,
			     "[explosion-transition] Cannot open overload.wav. Check media source and data files.");
		char *path = obs_module_file("explosion.effect");
		obs_enter_graphics();
		if (assets->valid && path) {
			effect = gs_effect_create_from_file(path, nullptr);
			layer = gs_texture_create(width, height, GS_RGBA, 1, nullptr, GS_DYNAMIC);
		}
		obs_leave_graphics();
		bfree(path);
		if (!ready())
			blog(LOG_ERROR,
			     "[explosion-transition] Missing or invalid data. Reinstall the complete plugin. Using cut.");
	}
	bool ready() const { return layer && effect; }
	void stop()
	{
		if (active.exchange(false))
			obs_source_remove_active_child(source, sound);
	}
	~Transition()
	{
		stop();
		obs_source_release(sound);
		obs_enter_graphics();
		gs_texture_destroy(layer);
		gs_effect_destroy(effect);
		obs_leave_graphics();
	}
};

void update(void *data, obs_data_t *settings)
{
	auto &tr = *static_cast<Transition *>(data);
	tr.shake = obs_data_get_bool(settings, "shake");
	if (!tr.sound)
		return;
	const float volume = float(std::clamp<long long>(obs_data_get_int(settings, "volume"), 0, 100)) * .01f;
	const auto mode = obs_data_get_int(settings, "monitoring");
	tr.output = mode != MonitorOnly && volume > 0.f;
	// Apply gain once on the shared source, before the monitor and mix paths split.
	if (obs_source_get_volume(tr.sound) != volume)
		obs_source_set_volume(tr.sound, volume);
	setMonitoring(tr.sound, mode == MonitorOnly || mode == MonitorAndOutput);
}

void draw(void *data, gs_texture_t *a, gs_texture_t *b, float t, uint32_t w, uint32_t h)
{
	auto &tr = *static_cast<Transition *>(data);
	int k = std::clamp(int(t * frames), 0, frames - 1);
	gs_texture_t *scene = k < 16 ? a : b;
	if (!w || !h)
		return;
	if (k != tr.last) {
		gs_texture_set_image(tr.layer, tr.assets->layers.data() + size_t(k) * stride, width * 4, false);
		tr.last = k;
	}
	float r = float(w) / float(h) * 9.f / 16.f;
	struct vec2 crop, offset;
	vec2_set(&crop, std::min(r, 1.f), std::min(1.f / r, 1.f));
	float f = float(k);
	float amp = tr.shake && k < 16 ? 19.f * (1.f - f / 16.f) * (1.f - f / 16.f) : 0.f;
	vec2_set(&offset, amp * std::sin(4.f * f) / 1280.f, amp * std::sin(2.f * f) / 720.f);
	auto param = [&](const char *key) {
		return gs_effect_get_param_by_name(tr.effect, key);
	};
	gs_effect_set_texture(param("sceneTex"), scene);
	gs_effect_set_texture(param("fireTex"), tr.layer);
	gs_effect_set_vec2(param("cropScale"), &crop);
	gs_effect_set_vec2(param("offsetUV"), &offset);
	gs_effect_set_bool(param("bypass"), k == 0 || k >= 88);
	bool previous = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(false);
	while (gs_effect_loop(tr.effect, "Draw"))
		gs_draw_sprite(nullptr, 0, w, h);
	gs_enable_framebuffer_srgb(previous);
}

bool renderAudio(void *data, uint64_t *ts, obs_source_audio_mix *out, uint32_t mixers, size_t channels, size_t hz)
{
	// The media source supplies OBS-aligned timestamps even for two silent scenes.
	auto &tr = *static_cast<Transition *>(data);
	bool hasScene = obs_transition_audio_render(
		tr.source, ts, out, mixers, channels, hz, [](void *, float t) { return 1.f - t; },
		[](void *, float t) { return t; });
	if (!tr.output || !tr.active || obs_source_audio_pending(tr.sound))
		return hasScene;
	const uint64_t stamp = obs_source_get_audio_timestamp(tr.sound);
	if (!stamp)
		return hasScene;
	if (!hasScene || stamp < *ts)
		*ts = stamp;
	obs_source_audio_mix child{};
	obs_source_get_audio_mix(tr.sound, &child);
	for (size_t m = 0; m < MAX_AUDIO_MIXES; ++m) {
		if (!(mixers & (1u << m)))
			continue;
		for (size_t ch = 0; ch < channels; ++ch) {
			auto *dest = out->output[m].data[ch];
			auto *src = child.output[m].data[ch];
			for (size_t i = 0; i < AUDIO_OUTPUT_FRAMES; ++i)
				dest[i] += src[i];
		}
	}
	return true;
}
} // namespace

extern "C" bool obs_module_load()
{
	obs_source_info info{};
	info.id = "explosion_transition";
	info.type = OBS_SOURCE_TYPE_TRANSITION;
	info.get_name = [](void *) {
		return obs_module_text("Name");
	};
	info.create = [](obs_data_t *s, obs_source_t *source) -> void * {
		auto *tr = new Transition(source);
		update(tr, s);
		return tr;
	};
	info.destroy = [](void *p) {
		delete static_cast<Transition *>(p);
	};
	info.update = update;
	info.get_defaults = [](obs_data_t *s) {
		obs_data_set_default_bool(s, "shake", true);
		obs_data_set_default_int(s, "volume", 100);
		obs_data_set_default_int(s, "monitoring", Off);
	};
	info.get_properties = [](void *) {
		auto *p = obs_properties_create();
		obs_properties_add_bool(p, "shake", obs_module_text("Shake"));
		auto *v = obs_properties_add_int_slider(p, "volume", obs_module_text("Volume"), 0, 100, 1);
		obs_property_int_set_suffix(v, "%");
		auto *m = obs_properties_add_list(p, "monitoring", obs_module_text("Monitoring"), OBS_COMBO_TYPE_LIST,
						  OBS_COMBO_FORMAT_INT);
		obs_property_list_add_int(m, obs_module_text("Off"), Off);
		obs_property_list_add_int(m, obs_module_text("MonitorOnly"), MonitorOnly);
		obs_property_list_add_int(m, obs_module_text("MonitorAndOutput"), MonitorAndOutput);
		obs_property_set_long_description(m, obs_module_text("MonitoringHelp"));
		return p;
	};
	info.enum_active_sources = [](void *p, obs_source_enum_proc_t cb, void *arg) {
		auto &tr = *static_cast<Transition *>(p);
		if (tr.active)
			cb(tr.source, tr.sound, arg);
	};
	info.transition_start = [](void *p) {
		auto &tr = *static_cast<Transition *>(p);
		// OBS may defer video source updates until the next video tick.
		auto *settings = obs_source_get_settings(tr.source);
		update(p, settings);
		obs_data_release(settings);
		if (!tr.sound || !tr.ready())
			return;
		if (tr.active)
			obs_source_media_restart(tr.sound);
		else
			tr.active = obs_source_add_active_child(tr.source, tr.sound);
	};
	info.transition_stop = [](void *p) {
		static_cast<Transition *>(p)->stop();
	};
	info.video_render = [](void *p, gs_effect_t *) {
		auto *tr = static_cast<Transition *>(p);
		if (!tr->ready()) {
			obs_transition_video_render_direct(tr->source, OBS_TRANSITION_SOURCE_B);
			return;
		}
		bool prev = gs_set_linear_srgb(true);
		obs_transition_video_render(tr->source, draw);
		gs_set_linear_srgb(prev);
	};
	info.audio_render = renderAudio;
	obs_register_source(&info);
	return true;
}
