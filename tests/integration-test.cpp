#include "fixture.hpp"
using namespace explosion_test;
// Stand in for the decoder while exercising libobs monitoring on a private preview.
static obs_source_t *lastSound;
static void register_audio_source()
{
	obs_source_info info{};
	info.id = "ffmpeg_source";
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_AUDIO;
	info.get_name = [](void *) { return "Test audio"; };
	info.create = [](obs_data_t *, obs_source_t *source) -> void * { return lastSound = source; };
	info.destroy = [](void *) {};
	obs_register_source(&info);
}

int main(int argc, char **argv)
{
	if ((argc != 5 && argc != 6) || !obs_test::start(argv[3], argv[4], 320, 180))
		return 2;
	if (!obs_test::load_plugin(argv[1], argv[2]))
		return 3;
	register_test_source();
	obs_audio_info audio{};
	audio.samples_per_sec = 48000;
	audio.speakers = SPEAKERS_STEREO;
	if (!obs_reset_audio(&audio))
		return 6;
	register_audio_source();
	auto solid = [](int channel) {
		return [channel](auto &p, uint32_t w, uint32_t h) {
			for (size_t i = 0; i < w * h; i++) {
				p[i * 4 + channel] = 255;
				p[i * 4 + 3] = 255;
				if (channel == 0 && i % w < 20)
					p[i * 4 + 1] = 255;
			}
		};
	};
	auto *a = create_test_source({320, 180, solid(0)}, "A");
	auto *b = create_test_source({320, 180, solid(2)}, "B");
	auto *tr = obs_source_create(kTransitionId, "transition", nullptr, nullptr);
	if (!tr || !a || !b || !obs_transition_fixed(tr))
		return 4;
	obs_transition_set_size(tr, 320, 180);
	auto *settings = obs_source_get_settings(tr);
	bool pass = obs_data_get_bool(settings, "shake") && obs_data_get_int(settings, "volume") == 100;
	auto capture = [&](float t) {
		Image img;
		if (!set_time(tr, a, b, t) || !render(tr, img))
			std::exit(5);
		return img;
	};
	if (argc == 6) {
		auto cut = capture(.4f);
		bool ok = cut.at(160, 90)[2] > 250 && cut.at(160, 90)[0] < 5;
		obs_data_release(settings);
		obs_source_release(tr);
		obs_source_release(a);
		obs_source_release(b);
		obs_shutdown();
		return ok ? 0 : 1;
	}
	pass &= obs_data_get_int(settings, "monitoring") == 0;
	auto *props = obs_source_properties(tr);
	auto *m = obs_properties_get(props, "monitoring");
	pass &= m && obs_property_list_item_count(m) == 3;
	obs_properties_destroy(props);
	auto initial = capture(kStartTime);
	auto shaking = capture(1.2f / 90);
	obs_data_set_bool(settings, "shake", false);
	obs_source_update(tr, settings);
	auto still = capture(1.2f / 90);
	auto covered = capture(.33f);
	auto fading = capture(.8f);
	auto end = capture(.99f);
	pass &= initial.at(160, 90)[0] > 250 && initial.at(160, 90)[2] < 5;
	pass &= shaking.at(18, 70)[1] < 50 && still.at(18, 70)[1] > 200;
	for (auto x : {1, 160, 318})
		for (auto y : {1, 90, 178}) {
			auto p = covered.at(x, y);
			pass &= p[0] > p[2] && p[1] > 0;
		}
	pass &= fading.at(160, 90)[2] > 100 && fading.at(160, 90)[2] < 250;
	pass &= end.at(160, 90)[2] > 250 && end.at(160, 90)[0] < 5;
	auto *liveSound = lastSound;
	auto *preview = obs_source_create_private(kTransitionId, "Preview", settings);
	if (!preview || !lastSound || lastSound == liveSound)
		return 7;
	obs_source_inc_active(preview);
	auto *opts = obs_data_create();
	for (int mode : {0, 1, 2, 0, 99}) {
		obs_data_set_int(opts, "monitoring", mode);
		obs_data_set_int(opts, "volume", mode == 2 ? 0 : 50);
		obs_source_update(preview, opts);
		obs_transition_set(preview, a);
		pass &= obs_transition_start(preview, OBS_TRANSITION_MODE_AUTO, 3000, b);
		pass &= (obs_source_get_monitoring_type(lastSound) != OBS_MONITORING_TYPE_NONE) ==
			(mode == 1 || mode == 2);
		pass &= obs_source_get_volume(lastSound) == (mode == 2 ? 0.f : .5f);
		pass &= obs_source_get_monitoring_type(liveSound) == OBS_MONITORING_TYPE_NONE;
		obs_transition_force_stop(preview);
	}
	obs_data_release(opts);
	obs_source_dec_active(preview);
	obs_source_release(preview);
	std::cout << "shake " << int(shaking.at(18, 70)[1]) << " still " << int(still.at(18, 70)[1]) << " fade "
		  << int(fading.at(160, 90)[2]) << " pass " << pass << "\n";
	obs_data_release(settings);
	obs_source_release(tr);
	obs_source_release(b);
	obs_source_release(a);
	obs_shutdown();
	return pass ? 0 : 1;
}
