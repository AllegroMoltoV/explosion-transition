#pragma once

#include "obs-test-env.hpp"

#include <obs.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace explosion_test {

constexpr const char *kTransitionId = "explosion_transition";
constexpr const char *kTestSourceId = "explosion_transition_test_source";

// 出力の画素。色はアルファを掛けた値で、フィルターの出力と同じ表現
struct Image {
	uint32_t width = 0;
	uint32_t height = 0;
	std::vector<uint8_t> rgba;

	const uint8_t *at(uint32_t x, uint32_t y) const { return &rgba[(static_cast<size_t>(y) * width + x) * 4]; }
};

// テスト用ソースの描き方。色はアルファを掛けない値で書く
using Painter = std::function<void(std::vector<uint8_t> &pixels, uint32_t width, uint32_t height)>;

// 次に作るテスト用ソースの大きさと描き方
struct SourceSpec {
	uint32_t width = 64;
	uint32_t height = 48;
	Painter paint;
};

inline SourceSpec next_spec;

struct TestSource {
	gs_texture_t *texture = nullptr;
	uint32_t width = 0;
	uint32_t height = 0;
	Painter paint;
};

inline bool rebuild_texture(TestSource &source)
{
	std::vector<uint8_t> pixels(static_cast<size_t>(source.width) * source.height * 4, 0);
	if (source.paint) {
		source.paint(pixels, source.width, source.height);
	}
	const uint8_t *data = pixels.data();
	obs_enter_graphics();
	gs_texture_destroy(source.texture);
	source.texture = gs_texture_create(source.width, source.height, GS_RGBA, 1, &data, 0);
	obs_leave_graphics();
	return source.texture != nullptr;
}

// 設定の width と height で大きさを変えられる。対象の大きさが変わったときの挙動の検査に使う
inline void update_source(void *data, obs_data_t *settings)
{
	auto *source = static_cast<TestSource *>(data);
	const auto width = static_cast<uint32_t>(obs_data_get_int(settings, "width"));
	const auto height = static_cast<uint32_t>(obs_data_get_int(settings, "height"));
	if (width > 0 && height > 0 && (width != source->width || height != source->height)) {
		source->width = width;
		source->height = height;
		rebuild_texture(*source);
	}
}

inline void register_test_source()
{
	obs_source_info info = {};
	info.id = kTestSourceId;
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO;
	info.get_name = [](void *) {
		return "Explosion test source";
	};
	info.create = [](obs_data_t *, obs_source_t *) -> void * {
		auto *source = new TestSource;
		source->width = next_spec.width;
		source->height = next_spec.height;
		source->paint = next_spec.paint;
		if (!rebuild_texture(*source)) {
			delete source;
			return nullptr;
		}
		return source;
	};
	info.destroy = [](void *data) {
		auto *source = static_cast<TestSource *>(data);
		obs_enter_graphics();
		gs_texture_destroy(source->texture);
		obs_leave_graphics();
		delete source;
	};
	info.update = update_source;
	info.get_width = [](void *data) {
		return static_cast<TestSource *>(data)->width;
	};
	info.get_height = [](void *data) {
		return static_cast<TestSource *>(data)->height;
	};
	info.video_render = [](void *data, gs_effect_t *effect) {
		auto *source = static_cast<TestSource *>(data);
		gs_effect_set_texture(gs_effect_get_param_by_name(effect, "image"), source->texture);
		gs_draw_sprite(source->texture, 0, source->width, source->height);
	};
	obs_register_source(&info);
}

inline obs_source_t *create_test_source(const SourceSpec &spec, const char *name = "source")
{
	next_spec = spec;
	return obs_source_create(kTestSourceId, name, nullptr, nullptr);
}

inline bool wait_frames(uint64_t count);

// 始まりとして描く進み具合。t = 0 にしない。新しい libobs (33.0.1 で確認) は、手動のトランジションの時刻を 0 にすると
// トランジションを取り消し、プラグインを通さずに前のシーンを描く (libobs/obs-source-transition.c:402-404)。
// 31.1.1 にはこの処理が無い。版によらずプラグインの描画を通すため、0 に十分近い正の値にする
constexpr float kStartTime = 0.001f;

// a から b への手動のトランジションを始め、進み具合を t に固定する。
// t >= 1 で一度描くと libobs はトランジションを終えたものとして扱い、以後プラグインの描画を呼ばない。
// そのため呼ぶたびに a だけの状態から始め直す。手動の時刻は次の tick で反映されるため、2 フレーム待ってから確かめる
inline bool set_time(obs_source_t *transition, obs_source_t *a, obs_source_t *b, float t)
{
	obs_transition_set(transition, a);
	if (!obs_transition_start(transition, OBS_TRANSITION_MODE_MANUAL, 0, b)) {
		std::cerr << "obs_transition_start failed\n";
		return false;
	}
	obs_transition_set_manual_torque(transition, 0.0f, 0.0f);
	obs_transition_set_manual_time(transition, t);
	if (!wait_frames(2)) {
		return false;
	}
	const float actual = obs_transition_get_time(transition);
	if (std::fabs(actual - t) > 1e-6f) {
		std::cerr << "transition time is " << actual << " (expected " << t << ")\n";
		return false;
	}
	return true;
}

inline bool wait_frames(uint64_t count)
{
	const uint64_t target = obs_get_total_frames() + count;
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
	while (obs_get_total_frames() < target) {
		if (std::chrono::steady_clock::now() > deadline) {
			std::cerr << "OBS graphics thread did not advance within five seconds\n";
			return false;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
	return true;
}

inline bool render(obs_source_t *source, Image &image)
{
	bool ok = false;
	const auto format = GS_RGBA;
	obs_enter_graphics();
	image.width = obs_source_get_width(source);
	image.height = obs_source_get_height(source);
	gs_texrender_t *output = gs_texrender_create(format, GS_ZS_NONE);
	gs_stagesurf_t *staging = gs_stagesurface_create(image.width, image.height, format);
	if (output && staging && gs_texrender_begin(output, image.width, image.height)) {
		vec4 clear = {};
		gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
		gs_ortho(0.0f, static_cast<float>(image.width), 0.0f, static_cast<float>(image.height), -100.0f,
			 100.0f);
		gs_blend_state_push();
		gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
		obs_source_video_render(source);
		gs_blend_state_pop();
		gs_texrender_end(output);
		gs_stage_texture(staging, gs_texrender_get_texture(output));
		uint8_t *mapped = nullptr;
		uint32_t stride = 0;
		if (gs_stagesurface_map(staging, &mapped, &stride)) {
			image.rgba.resize(static_cast<size_t>(image.width) * image.height * 4);
			for (uint32_t y = 0; y < image.height; ++y) {
				const uint8_t *row = mapped + static_cast<size_t>(y) * stride;
				uint8_t *dst = &image.rgba[static_cast<size_t>(y) * image.width * 4];
				std::copy(row, row + image.width * 4, dst);
			}
			gs_stagesurface_unmap(staging);
			ok = true;
		}
	}
	if (!ok) {
		std::cerr << "failed to render the source\n";
	}
	gs_stagesurface_destroy(staging);
	gs_texrender_destroy(output);
	obs_leave_graphics();
	return ok;
}

} // namespace explosion_test
