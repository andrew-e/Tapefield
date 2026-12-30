#include "PlexweaveWidget.hpp"

#include <cmath>

#include "../Plexweave.hpp"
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

		nvgFillColor(args.vg, nvgRGB(0xd8, 0xa5, 0x72));
		nvgFontSize(args.vg, mm2px(3.4f));
		nvgText(args.vg, mm2px(6.f), mm2px(8.2f), "PLEXWEAVE", NULL);
		nvgFillColor(args.vg, nvgRGB(0x8f, 0xa8, 0xa8));
		nvgFontSize(args.vg, mm2px(2.1f));
		nvgText(args.vg, mm2px(6.f), mm2px(12.0f), "STEREO NETWORK TEXTURIZER", NULL);

		nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		auto text = [&](float x, float y, const char* t) {
			nvgText(args.vg, mm2px(x), mm2px(y), t, NULL);
		};
		nvgFillColor(args.vg, nvgRGB(0xb8, 0xc9, 0xc9));
		nvgFontSize(args.vg, mm2px(2.05f));
		text(4.8f, 16.3f, "IN L");
		text(14.7f, 16.3f, "IN R");
		text(26.2f, 16.3f, "LEVEL");
		text(38.f, 16.3f, "MIX");
		text(67.2f, 16.3f, "OUT L");
		text(77.1f, 16.3f, "OUT R");
		text(51.5f, 96.6f, "SEND");
		text(64.f, 96.6f, "CV OUT");
		text(9.5f, 110.8f, "SKEW");
		text(22.f, 110.8f, "MODE");

		nvgFillColor(args.vg, nvgRGB(0xd8, 0xa5, 0x72));
		nvgFontSize(args.vg, mm2px(2.4f));
		text(9.5f, 46.4f, "WEAVE");
		text(51.5f, 46.4f, "SIZE");
		text(9.5f, 64.8f, "DECAY");
		text(51.5f, 64.8f, "LINK");
		text(9.5f, 80.3f, "DIFFUSE");
		text(51.5f, 80.3f, "COLOR");
		text(9.5f, 95.8f, "WILD");

		nvgFillColor(args.vg, nvgRGB(0x8f, 0xa8, 0xa8));
		nvgFontSize(args.vg, mm2px(1.7f));
		const float ys[] = {55.f, 71.5f, 87.f, 102.5f};
		text(47.4f, 16.3f, "AMOUNT");
		text(55.9f, 16.3f, "CV");
		for (int row = 0; row < 3; ++row) {
			for (float x : {22.f, 64.f})
				text(x, ys[row] - 6.f, "AMOUNT");
			for (float x : {33.5f, 75.5f})
				text(x, ys[row] - 6.f, "CV");
		}
		text(22.f, ys[3] - 6.f, "CV");
		nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
		text(31.f, 115.6f, "INVERSE");
		text(31.f, 120.4f, "TANDEM");
	}
};

struct PlexusDisplay : Widget {
	Plexweave* module = nullptr;

	void draw(const DrawArgs& args) override {
		PlexweaveSnapshot s;
		if (module) {
			readSnapshot(module, s);
		}

		NVGcontext* vg = args.vg;
		float w = box.size.x;
		float h = box.size.y;

		nvgBeginPath(vg);
		nvgRoundedRect(vg, 1.f, 1.f, w - 2.f, h - 2.f, mm2px(1.6f));
		nvgFillColor(vg, nvgRGB(0x04, 0x10, 0x12));
		nvgFill(vg);
		nvgStrokeColor(vg, s.send ? nvgRGB(0x4b, 0x7a, 0x7b) : nvgRGB(0x7d, 0x5a, 0x38));
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);

		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		nvgFontFaceId(vg, font->handle);

		// The screen is wide and shallow: the network fills the left side and
		// four rows of readouts fill the right. Everything scales with the height.
		const float pad = mm2px(1.8f);
		const float cellX = mm2px(2.3f);
		const float gx = pad + mm2px(0.6f);
		const float gy = pad + mm2px(0.4f);
		const float cellY = (h - 2.f * gy) / 7.f;
		const float rx = gx + 7.f * cellX + mm2px(3.6f);
		const float right = w - pad;
		const float row = (h - 2.f * pad) / 4.f;
		float density = s.density;
		int active = std::max(1, std::min(8, s.activePaths));

		nvgFontSize(vg, mm2px(1.7f));
		nvgFillColor(vg, nvgRGB(0xb8, 0xc9, 0xc9));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
		nvgText(vg, rx, pad, "NETWORK", NULL);
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
		std::string sizeText = s.sizeMs >= 100.f ? string::f("%.0f ms", s.sizeMs) : string::f("%.1f ms", s.sizeMs);
		nvgText(vg, right, pad, sizeText.c_str(), NULL);

		for (int r = 0; r < 8; ++r) {
			for (int c = 0; c < 8; ++c) {
				float x = gx + c * cellX;
				float y = gy + r * cellY;
				float a = 0.10f + 0.32f * density;
				nvgBeginPath(vg);
				nvgCircle(vg, x, y, mm2px(0.34f));
				nvgFillColor(vg, nvgRGBA(0x4b, (unsigned char) (0x7a + 30 * density), 0x7b, (unsigned char) (255 * a)));
				nvgFill(vg);
			}
		}

		// The network is drawn as a collapsed path: dense cross-links at low
		// Plexus, a single bright chain as the topology becomes an echo.
		for (int i = 0; i < active; ++i) {
			int c0 = i;
			int c1 = (i + 1) % active;
			float x0 = gx + c0 * cellX;
			float y0 = gy + c0 * cellY;
			float x1 = gx + c1 * cellX;
			float y1 = gy + c1 * cellY;
			nvgBeginPath(vg);
			nvgMoveTo(vg, x0, y0);
			nvgLineTo(vg, x1, y1);
			nvgStrokeColor(vg, nvgRGBA(0xd8, 0xa5, 0x72, (unsigned char) (60 + 170 * (1.f - density))));
			nvgStrokeWidth(vg, mm2px(0.45f));
			nvgStroke(vg);
		}
		for (int i = 0; i < active; ++i) {
			for (int j = 0; j < active; ++j) {
				if (i == j || (j == (i + 1) % active))
					continue;
				float a = density * 0.20f;
				if (a < 0.02f)
					continue;
				nvgBeginPath(vg);
				nvgMoveTo(vg, gx + i * cellX, gy + i * cellY);
				nvgLineTo(vg, gx + j * cellX, gy + j * cellY);
				nvgStrokeColor(vg, nvgRGBA(0x4b, 0x7a, 0x7b, (unsigned char) (255 * a)));
				nvgStrokeWidth(vg, 0.7f);
				nvgStroke(vg);
			}
		}

		// Size / repeat readout.
		const float ry = pad + row;
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
		nvgFillColor(vg, nvgRGB(0x8f, 0xa8, 0xa8));
		nvgFontSize(vg, mm2px(1.7f));
		nvgText(vg, rx, ry, "REPEAT", NULL);
		nvgFillColor(vg, nvgRGB(0xd8, 0xa5, 0x72));
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
		std::string repeat = s.echoMs >= 1000.f ? string::f("%.2f s", s.echoMs / 1000.f) : string::f("%.0f ms", s.echoMs);
		nvgText(vg, right, ry, repeat.c_str(), NULL);

		// Stereo meters.
		const float meterY = pad + 2.f * row;
		const float meterW = right - rx;
		for (int ch = 0; ch < 2; ++ch) {
			float level = std::min(1.f, std::fabs(ch == 0 ? s.wetL : s.wetR));
			float y = meterY + ch * mm2px(1.4f);
			nvgBeginPath(vg);
			nvgRect(vg, rx, y, meterW, mm2px(0.9f));
			nvgFillColor(vg, nvgRGB(0x18, 0x2d, 0x30));
			nvgFill(vg);
			nvgBeginPath(vg);
			nvgRect(vg, rx, y, meterW * level, mm2px(0.9f));
			nvgFillColor(vg, ch == 0 ? nvgRGB(0x4b, 0xb8, 0xa8) : nvgRGB(0xd8, 0xa5, 0x72));
			nvgFill(vg);
		}

		nvgFontSize(vg, mm2px(1.5f));
		nvgFillColor(vg, nvgRGB(0x8f, 0xa8, 0xa8));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM);
		nvgText(vg, rx, h - pad, density > 0.5f ? "DENSE" : "ECHO", NULL);
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BOTTOM);
		nvgText(vg, right, h - pad, s.send ? "SEND OPEN" : "SEND CLOSED", NULL);
	}
};

} // namespace

PlexweaveWidget::PlexweaveWidget(Plexweave* module) {
	this->module = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Plexweave.svg")));

	addChild(createWidgetCentered<ScrewSilver>(Vec(10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(10, box.size.y - 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, box.size.y - 10)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	PlexusDisplay* display = createWidget<PlexusDisplay>(P(0.8f, 29.4f));
	display->module = module;
	display->setSize(mm2px(Vec(80.4f, 13.1f)));
	addChild(display);

	// In, Level, Mix and Out across the top, in the same order on every module that has them.
	addInput(createInputCentered<PJ301MPort>(P(4.8f, 22.5f), module, Plexweave::AUDIO_L_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(14.7f, 22.5f), module, Plexweave::AUDIO_R_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(26.2f, 22.5f), module, Plexweave::LEVEL_PARAM));
	addParam(createParamCentered<RoundBlackKnob>(P(38, 22.5f), module, Plexweave::MIX_PARAM));
	addParam(createParamCentered<Trimpot>(P(47.4f, 22.5f), module, Plexweave::ATT_MIX_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(55.9f, 22.5f), module, Plexweave::MIX_CV_INPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(67.2f, 22.5f), module, Plexweave::AUDIO_L_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(77.1f, 22.5f), module, Plexweave::AUDIO_R_OUTPUT));

	// Every knob with its CV amount and CV input beside it.
	addParam(createParamCentered<RoundLargeBlackKnob>(P(9.5f, 55), module, Plexweave::PLEXUS_PARAM));
	addParam(createParamCentered<Trimpot>(P(22, 55), module, Plexweave::ATT_PLEXUS_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(33.5f, 55), module, Plexweave::PLEXUS_CV_INPUT));
	addParam(createParamCentered<RoundLargeBlackKnob>(P(51.5f, 55), module, Plexweave::SIZE_PARAM));
	addParam(createParamCentered<Trimpot>(P(64, 55), module, Plexweave::ATT_SIZE_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(75.5f, 55), module, Plexweave::SIZE_CV_INPUT));

	addParam(createParamCentered<RoundBlackKnob>(P(9.5f, 71.5f), module, Plexweave::DECAY_PARAM));
	addParam(createParamCentered<Trimpot>(P(22, 71.5f), module, Plexweave::ATT_DECAY_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(33.5f, 71.5f), module, Plexweave::DECAY_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(51.5f, 71.5f), module, Plexweave::COUPLE_PARAM));
	addParam(createParamCentered<Trimpot>(P(64, 71.5f), module, Plexweave::ATT_COUPLE_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(75.5f, 71.5f), module, Plexweave::COUPLE_CV_INPUT));

	addParam(createParamCentered<RoundBlackKnob>(P(9.5f, 87), module, Plexweave::DIFFUSE_PARAM));
	addParam(createParamCentered<Trimpot>(P(22, 87), module, Plexweave::ATT_DIFFUSE_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(33.5f, 87), module, Plexweave::DIFFUSE_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(51.5f, 87), module, Plexweave::COLOR_PARAM));
	addParam(createParamCentered<Trimpot>(P(64, 87), module, Plexweave::ATT_COLOR_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(75.5f, 87), module, Plexweave::COLOR_CV_INPUT));

	addParam(createParamCentered<RoundBlackKnob>(P(9.5f, 102.5f), module, Plexweave::WILD_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(22, 102.5f), module, Plexweave::WILD_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(51.5f, 102.5f), module, Plexweave::SEND_INPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(64, 102.5f), module, Plexweave::CV_OUTPUT));

	addParam(createParamCentered<RoundBlackKnob>(P(9.5f, 118), module, Plexweave::SKEW_PARAM));
	addParam(createParamCentered<VCVButton>(P(22, 118), module, Plexweave::SKEW_MODE_PARAM));
	addChild(createLightCentered<SmallLight<YellowLight>>(P(29, 115.6f), module, Plexweave::SKEW_INVERSE_LIGHT));
	addChild(createLightCentered<SmallLight<GreenLight>>(P(29, 120.4f), module, Plexweave::SKEW_TANDEM_LIGHT));

	// 18 HP: the control layout is centred in a wider panel than the original 16 HP draft.
	const float offset = mm2px(5.08f);
	for (Widget* w : children) {
		if (w == getPanel() || dynamic_cast<ScrewSilver*>(w))
			continue;
		w->box.pos.x += offset;
	}
}

void PlexweaveWidget::appendContextMenu(Menu* menu) {
	Plexweave* module = dynamic_cast<Plexweave*>(this->module);
	if (!module)
		return;
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Network"));
	menu->addChild(createIndexPtrSubmenuItem("Skew mode", {"Off", "Inverse", "Tandem"}, &module->skewMode));
	menu->addChild(createIndexSubmenuItem("Weave knob direction", {"Dense -> echoes (clockwise)", "Echoes -> dense (clockwise)"},
		[=]() { return module->engine.echoAtClockwise ? 0 : 1; },
		[=](size_t i) { module->engine.echoAtClockwise = (i == 0); }));
	menu->addChild(createIndexSubmenuItem("Decay law", {"Feedback per cycle (repeats constant)", "Fixed decay time"},
		[=]() { return module->engine.decayLaw; },
		[=](size_t i) { module->engine.decayLaw = (int) i; }));
	menu->addChild(createIndexPtrSubmenuItem("CV Out follows", {"Wet signal", "Input"}, &module->cvOutSource));
}

} // namespace tapefield
