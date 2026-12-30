#include "MimeoweaveWidget.hpp"

#include <cmath>

#include "../Mimeoweave.hpp"
#include "../plugin.hpp"

namespace tapefield {
namespace {

Vec P(float x, float y) {
	return mm2px(Vec(x, y));
}

struct PanelLabels : Widget {
	void draw(const DrawArgs& args) override {
		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		nvgFontFaceId(args.vg, font->handle);
		nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);

		nvgFillColor(args.vg, nvgRGB(0xe8, 0xc9, 0x7a));
		nvgFontSize(args.vg, mm2px(3.2f));
		nvgText(args.vg, mm2px(5.5f), mm2px(8.f), "MIMEOWEAVE", NULL);
		nvgFillColor(args.vg, nvgRGB(0x8f, 0xb8, 0xc8));
		nvgFontSize(args.vg, mm2px(1.9f));
		nvgText(args.vg, mm2px(5.8f), mm2px(11.4f), "MULTI-ZONE COLOR REPEATER", NULL);

		nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgFillColor(args.vg, nvgRGB(0xc8, 0xd6, 0xd6));
		nvgFontSize(args.vg, mm2px(1.75f));
		auto text = [&](float x, float y, const char* t) {
			nvgText(args.vg, mm2px(x), mm2px(y), t, NULL);
		};
		text(9.f, 16.3f, "IN L");
		text(21.f, 16.3f, "IN R");
		text(37.f, 16.3f, "MIX");
		text(63.5f, 16.3f, "OUT L");
		text(75.f, 16.3f, "OUT R");
		text(51.f, 50.4f, "DOPPLER");
		text(63.5f, 50.4f, "TEMPO");
		text(75.f, 50.4f, "RATE OUT");

		nvgFillColor(args.vg, nvgRGB(0xe8, 0xc9, 0x7a));
		nvgFontSize(args.vg, mm2px(2.1f));
		text(51.f, 32.f, "ZONE");
		text(9.f, 50.2f, "RATE");
		text(9.f, 67.2f, "REPEATS");
		text(51.f, 67.2f, "COLOR");
		text(9.f, 84.2f, "SMEAR");
		text(51.f, 84.2f, "WILD");
		text(9.f, 103.2f, "HOLD");
		text(37.f, 103.2f, "FLIP");
		text(66.f, 103.2f, "SKEW");

		nvgFillColor(args.vg, nvgRGB(0x8f, 0xb8, 0xc8));
		nvgFontSize(args.vg, mm2px(1.6f));
		text(63.5f, 32.2f, "AMOUNT");
		text(21.f, 50.4f, "AMOUNT");
		text(63.5f, 67.4f, "AMOUNT");
		text(48.5f, 16.3f, "CV");
		text(75.f, 32.2f, "CV");
		text(32.5f, 50.4f, "CV");
		text(21.f, 67.4f, "CV");
		text(75.f, 67.4f, "CV");
		text(21.f, 84.4f, "CV");
		text(63.5f, 84.4f, "CV");
		text(20.5f, 103.4f, "GATE");
		text(48.5f, 103.4f, "GATE");
	}
};

struct ZoneWindow : Widget {
	Mimeoweave* module = nullptr;

	void draw(const DrawArgs& args) override {
		MimeoSnapshot s;
		if (module) {
			readSnapshot(module, s);
		}
		static const NVGcolor zoneColors[8] = {
			nvgRGB(0x77, 0x55, 0xaa), nvgRGB(0x44, 0x88, 0xdd),
			nvgRGB(0x33, 0xb8, 0xb8), nvgRGB(0x6a, 0xc8, 0x6a),
			nvgRGB(0xd8, 0xc8, 0x55), nvgRGB(0xe8, 0x99, 0x55),
			nvgRGB(0xe8, 0x66, 0x55), nvgRGB(0xd8, 0x55, 0x99)
		};
		NVGcontext* vg = args.vg;
		float w = box.size.x;
		float h = box.size.y;
		int z = std::max(0, std::min(7, (int) std::lround(s.zone)));
		nvgBeginPath(vg);
		nvgRoundedRect(vg, 1.f, 1.f, w - 2.f, h - 2.f, mm2px(1.1f));
		nvgFillColor(vg, nvgRGB(0x06, 0x10, 0x13));
		nvgFill(vg);
		bool flashOff = s.pingPong && std::fmod(rack::system::getTime(), 0.5) > 0.25;
		nvgStrokeColor(vg, flashOff ? nvgRGB(0x18, 0x2d, 0x30) : zoneColors[z]);
		nvgStrokeWidth(vg, 1.2f);
		nvgStroke(vg);
		float barW = (w - 2.f) / 8.f;
		for (int i = 0; i < 8; ++i) {
			nvgBeginPath(vg);
			nvgRect(vg, 1.f + i * barW, 1.f, barW - 1.f, mm2px(1.6f));
			nvgFillColor(vg, i == z ? zoneColors[i] : nvgRGBA(0x18, 0x2d, 0x30, 220));
			nvgFill(vg);
		}
		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		nvgFontFaceId(vg, font->handle);
		nvgFontSize(vg, mm2px(2.4f));
		nvgFillColor(vg, zoneColors[z]);
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
		nvgText(vg, mm2px(2.2f), h * 0.55f, string::f("ZONE %d", z).c_str(), NULL);
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
		nvgFontSize(vg, mm2px(1.7f));
		nvgFillColor(vg, nvgRGB(0xb8, 0xc9, 0xc9));
		std::string dt = s.delayMs >= 1000.f ? string::f("%.2f s", s.delayMs / 1000.f) : string::f("%.1f ms", s.delayMs);
		nvgText(vg, w - mm2px(2.2f), h * 0.55f, dt.c_str(), NULL);
		if (s.hold) {
			nvgFillColor(vg, nvgRGB(0xe8, 0x72, 0x52));
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgFontSize(vg, mm2px(1.4f));
			nvgText(vg, w * 0.5f, h * 0.85f, "HOLD", NULL);
		}
	}
};

} // namespace

MimeoweaveWidget::MimeoweaveWidget(Mimeoweave* module) {
	this->module = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Mimeoweave.svg")));

	addChild(createWidgetCentered<ScrewSilver>(Vec(10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(10, box.size.y - 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, box.size.y - 10)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	// Every CV input sits beside the knob it moves, after its amount if it has one.
	// In, Mix and Out across the top.
	addInput(createInputCentered<PJ301MPort>(P(9, 22.5f), module, Mimeoweave::AUDIO_L_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(21, 22.5f), module, Mimeoweave::AUDIO_R_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(37, 22.5f), module, Mimeoweave::MIX_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(48.5f, 22.5f), module, Mimeoweave::MIX_CV_INPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(63.5f, 22.5f), module, Mimeoweave::AUDIO_L_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(75, 22.5f), module, Mimeoweave::AUDIO_R_OUTPUT));

	// The zone display with everything that moves it.
	ZoneWindow* zoneWindow = createWidget<ZoneWindow>(P(4.f, 32.f));
	zoneWindow->module = module;
	zoneWindow->setSize(mm2px(Vec(39.f, 12.f)));
	addChild(zoneWindow);
	addParam(createParamCentered<RoundBlackKnob>(P(51, 38.8f), module, Mimeoweave::ZONE_PARAM));
	addParam(createParamCentered<Trimpot>(P(63.5f, 38.8f), module, Mimeoweave::ATT_ZONE_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(75, 38.8f), module, Mimeoweave::ZONE_CV_INPUT));

	// Rate, and the jacks that go with it.
	addParam(createParamCentered<RoundBlackKnob>(P(9, 57), module, Mimeoweave::RATE_PARAM));
	addParam(createParamCentered<Trimpot>(P(21, 57), module, Mimeoweave::ATT_RATE_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(32.5f, 57), module, Mimeoweave::RATE_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(51, 57), module, Mimeoweave::MICRO_RATE_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(63.5f, 57), module, Mimeoweave::TEMPO_INPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(75, 57), module, Mimeoweave::RATE_OUTPUT));

	addParam(createParamCentered<RoundBlackKnob>(P(9, 74), module, Mimeoweave::REPEATS_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(21, 74), module, Mimeoweave::REPEATS_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(51, 74), module, Mimeoweave::COLOR_PARAM));
	addParam(createParamCentered<Trimpot>(P(63.5f, 74), module, Mimeoweave::ATT_COLOR_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(75, 74), module, Mimeoweave::COLOR_CV_INPUT));

	addParam(createParamCentered<RoundBlackKnob>(P(9, 91), module, Mimeoweave::HALO_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(21, 91), module, Mimeoweave::HALO_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(51, 91), module, Mimeoweave::WILD_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(63.5f, 91), module, Mimeoweave::WILD_CV_INPUT));

	addParam(createParamCentered<VCVButton>(P(9, 110), module, Mimeoweave::HOLD_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(20.5f, 110), module, Mimeoweave::HOLD_INPUT));
	addParam(createParamCentered<VCVButton>(P(37, 110), module, Mimeoweave::FLIP_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(48.5f, 110), module, Mimeoweave::FLIP_INPUT));
	addParam(createParamCentered<VCVButton>(P(66, 110), module, Mimeoweave::SKEW_PARAM));
	addChild(createLightCentered<SmallLight<BlueLight>>(P(9, 116), module, Mimeoweave::HOLD_LIGHT));
	addChild(createLightCentered<SmallLight<YellowLight>>(P(37, 116), module, Mimeoweave::FLIP_LIGHT));
	addChild(createLightCentered<SmallLight<GreenLight>>(P(66, 116), module, Mimeoweave::SKEW_LIGHT));

	// 18 HP: the control layout is centred in a wider panel than the original 16 HP draft.
	const float offset = mm2px(5.08f);
	for (Widget* w : children) {
		if (w == getPanel() || dynamic_cast<ScrewSilver*>(w))
			continue;
		w->box.pos.x += offset;
	}
}

void MimeoweaveWidget::appendContextMenu(Menu* menu) {
	Mimeoweave* module = dynamic_cast<Mimeoweave*>(this->module);
	if (!module)
		return;
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Input"));
	menu->addChild(createIndexPtrSubmenuItem("Input gain",
		{"-3 dB", "Unity", "+3 dB", "+6 dB"},
		&module->inputGainStep));
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Stereo"));
	menu->addChild(createBoolPtrMenuItem("Ping Pong (or hold Skew)", "", &module->pingPong));
	menu->addChild(createBoolPtrMenuItem("Swap feedback L/R (extra)", "", &module->swap));
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Behaviour"));
	menu->addChild(createBoolMenuItem("Doppler CV 1 V/oct in Zone 1 too", "",
		[=]() { return module->engine.zone1Exponential; },
		[=](bool v) { module->engine.zone1Exponential = v; }));
	menu->addChild(createIndexSubmenuItem("Noise floor", {"Quiet (-96 dB)", "Vintage (-84 dB)", "Off"},
		[=]() { return module->engine.noiseFloor; },
		[=](size_t i) { module->engine.noiseFloor = (int) i; }));
	menu->addChild(createIndexSubmenuItem("Zone/tempo crossfade", {"5 ms", "20 ms", "50 ms"},
		[=]() { float ms = module->engine.crossfadeSeconds * 1000.f; return ms < 10.f ? 0 : (ms < 35.f ? 1 : 2); },
		[=](size_t i) { const float v[] = {0.005f, 0.02f, 0.05f}; module->engine.crossfadeSeconds = v[i]; }));
}

} // namespace tapefield
