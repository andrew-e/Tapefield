#include "WobbleweaveWidget.hpp"

#include <cmath>

#include "../Wobbleweave.hpp"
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

		nvgFillColor(args.vg, nvgRGB(0xe8, 0x9a, 0x72));
		nvgFontSize(args.vg, mm2px(3.0f));
		nvgText(args.vg, mm2px(6.2f), mm2px(7.8f), "WOBBLEWEAVE", NULL);
		nvgFillColor(args.vg, nvgRGB(0xe8, 0xc9, 0x7a));
		nvgFontSize(args.vg, mm2px(1.9f));
		nvgText(args.vg, mm2px(6.2f), mm2px(11.2f), "CHAOTIC RANDOM VOLTAGES", NULL);

		nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgFillColor(args.vg, nvgRGB(0xc8, 0xd6, 0xd6));
		nvgFontSize(args.vg, mm2px(1.85f));
		nvgText(args.vg, mm2px(9.f), mm2px(14.2f), "SMOOTH", NULL);
		nvgText(args.vg, mm2px(30.f), mm2px(14.2f), "RING", NULL);
		nvgText(args.vg, mm2px(51.f), mm2px(14.2f), "WOBBLE", NULL);

		nvgFillColor(args.vg, nvgRGB(0xe8, 0x9a, 0x72));
		nvgFontSize(args.vg, mm2px(2.1f));
		nvgText(args.vg, mm2px(8.f), mm2px(41.0f), "S&H IN", NULL);
		nvgText(args.vg, mm2px(30.f), mm2px(41.0f), "SPREAD", NULL);
		nvgText(args.vg, mm2px(52.f), mm2px(41.0f), "STEPPED", NULL);
		nvgText(args.vg, mm2px(8.f), mm2px(57.0f), "STEER", NULL);
		nvgText(args.vg, mm2px(30.f), mm2px(57.0f), "WOBBLE", NULL);
		nvgText(args.vg, mm2px(52.f), mm2px(57.0f), "SMOOTH", NULL);
		nvgText(args.vg, mm2px(52.f), mm2px(73.0f), "WOBBLE CV", NULL);
		nvgText(args.vg, mm2px(8.f), mm2px(73.0f), "WILD CV", NULL);
		nvgText(args.vg, mm2px(30.f), mm2px(72.5f), "WILD", NULL);

		nvgFillColor(args.vg, nvgRGB(0x8f, 0xb8, 0xc8));
		nvgFontSize(args.vg, mm2px(1.9f));
		nvgText(args.vg, mm2px(8.f), mm2px(88.0f), "SPEED CV", NULL);
		nvgText(args.vg, mm2px(30.f), mm2px(86.0f), "AMT", NULL);
		nvgText(args.vg, mm2px(52.f), mm2px(88.0f), "BURST", NULL);
		nvgText(args.vg, mm2px(8.f), mm2px(103.0f), "EXT CLK", NULL);
		nvgText(args.vg, mm2px(30.f), mm2px(97.0f), "SPEED", NULL);
		nvgText(args.vg, mm2px(52.f), mm2px(103.0f), "INT CLK", NULL);

		nvgFillColor(args.vg, nvgRGB(0xe8, 0xc9, 0x7a));
		nvgFontSize(args.vg, mm2px(1.8f));
		nvgText(args.vg, mm2px(12.f), mm2px(126.0f), "SAMPLE", NULL);
	}
};

struct WobbleDisplay : Widget {
	Wobbleweave* module = nullptr;

	void drawTrace(NVGcontext* vg, const float* trace, int write, float x, float y, float w, float h, NVGcolor color) {
		nvgBeginPath(vg);
		for (int i = 0; i < 64; ++i) {
			int idx = (write + i) % 64;
			float px = x + w * (i / 63.f);
			float py = y + h - h * std::max(0.f, std::min(1.f, trace[idx]));
			if (i == 0)
				nvgMoveTo(vg, px, py);
			else
				nvgLineTo(vg, px, py);
		}
		nvgStrokeColor(vg, color);
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);
	}

	void draw(const DrawArgs& args) override {
		WobbleSnapshot s;
		if (module) {
			readSnapshot(module, s);
		}

		NVGcontext* vg = args.vg;
		float w = box.size.x;
		float h = box.size.y;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, 1.f, 1.f, w - 2.f, h - 2.f, mm2px(1.4f));
		nvgFillColor(vg, nvgRGB(0x07, 0x10, 0x13));
		nvgFill(vg);
		nvgStrokeColor(vg, s.frozen ? nvgRGB(0xd8, 0x6a, 0x52) : nvgRGB(0x4b, 0x7a, 0x7b));
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);

		float margin = mm2px(1.3f);
		float top = mm2px(1.1f);
		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		nvgFontFaceId(vg, font->handle);
		nvgFontSize(vg, mm2px(1.35f));
		nvgFillColor(vg, nvgRGB(0x8f, 0xa8, 0xa8));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
		nvgText(vg, margin, top, "FIELD", NULL);
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
		std::string clock = s.clockHz >= 10.f ? string::f("%.0f Hz", s.clockHz) : string::f("%.2f Hz", s.clockHz);
		nvgText(vg, w - margin, top, clock.c_str(), NULL);

		float gx = margin + mm2px(0.5f);
		float gy = top + mm2px(2.2f);
		float gw = w - margin * 2.f - mm2px(1.f);
		float gh = h - mm2px(4.0f);
		for (int i = 1; i < 4; ++i) {
			float y = gy + gh * i / 4.f;
			nvgBeginPath(vg);
			nvgMoveTo(vg, gx, y);
			nvgLineTo(vg, gx + gw, y);
			nvgStrokeColor(vg, nvgRGB(0x18, 0x2d, 0x30));
			nvgStrokeWidth(vg, 0.6f);
			nvgStroke(vg);
		}
		drawTrace(vg, s.traceStepped, s.traceWrite, gx, gy, gw, gh, nvgRGB(0xe8, 0xc9, 0x7a));
		drawTrace(vg, s.traceSmooth, s.traceWrite, gx, gy, gw, gh, nvgRGB(0x4b, 0xc8, 0xb8));
		drawTrace(vg, s.traceWoggle, s.traceWrite, gx, gy, gw, gh, nvgRGB(0xe8, 0x72, 0x52));

		nvgFontSize(vg, mm2px(1.25f));
		nvgFillColor(vg, s.frozen ? nvgRGB(0xe8, 0x9a, 0x72) : nvgRGB(0x8f, 0xa8, 0xa8));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM);
		nvgText(vg, margin, h - mm2px(0.6f), s.frozen ? "HOLD" : (s.sampleTick ? "SAMPLE" : "RUN"), NULL);
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BOTTOM);
		nvgText(vg, w - margin, h - mm2px(0.6f), s.burstGate > 0.5f ? "BURST" : "IDLE", NULL);
	}
};

} // namespace

WobbleweaveWidget::WobbleweaveWidget(Wobbleweave* module) {
	this->module = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Wobbleweave.svg")));

	addChild(createWidgetCentered<ScrewSilver>(Vec(10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(10, box.size.y - 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, box.size.y - 10)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	WobbleDisplay* display = createWidget<WobbleDisplay>(P(5.5f, 23.f));
	display->module = module;
	display->setSize(mm2px(Vec(50.f, 12.f)));
	addChild(display);

	addOutput(createOutputCentered<PJ301MPort>(P(9, 19), module, Wobbleweave::SMOOTH_VCO_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(30, 19), module, Wobbleweave::RING_MOD_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(51, 19), module, Wobbleweave::WOGGLE_VCO_OUTPUT));

	addInput(createInputCentered<PJ301MPort>(P(8, 47), module, Wobbleweave::EGO_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(30, 47), module, Wobbleweave::EGO_ID_PARAM));
	addOutput(createOutputCentered<PJ301MPort>(P(52, 47), module, Wobbleweave::STEPPED_OUTPUT));

	addInput(createInputCentered<PJ301MPort>(P(8, 63), module, Wobbleweave::INFLUENCE_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(30, 63), module, Wobbleweave::WOGGLE_PARAM));
	addOutput(createOutputCentered<PJ301MPort>(P(52, 63), module, Wobbleweave::SMOOTH_CV_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(52, 79), module, Wobbleweave::WOGGLE_CV_OUTPUT));

	addInput(createInputCentered<PJ301MPort>(P(8, 79), module, Wobbleweave::WILD_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(30, 79), module, Wobbleweave::WILD_PARAM));

	addInput(createInputCentered<PJ301MPort>(P(8, 94), module, Wobbleweave::SPEED_CV_INPUT));
	addParam(createParamCentered<Trimpot>(P(30, 92), module, Wobbleweave::SPEED_ATT_PARAM));
	addOutput(createOutputCentered<PJ301MPort>(P(52, 94), module, Wobbleweave::BURST_OUTPUT));

	addInput(createInputCentered<PJ301MPort>(P(8, 109), module, Wobbleweave::EXT_CLOCK_INPUT));
	addParam(createParamCentered<RoundHugeBlackKnob>(P(30, 109), module, Wobbleweave::SPEED_PARAM));
	addOutput(createOutputCentered<PJ301MPort>(P(52, 109), module, Wobbleweave::CLOCK_OUTPUT));

	addParam(createParamCentered<VCVButton>(P(12, 121), module, Wobbleweave::DISTURB_PARAM));
	addChild(createLightCentered<MediumLight<BlueLight>>(P(30, 121), module, Wobbleweave::SYSTEM_CLOCK_LIGHT));
	addChild(createLightCentered<MediumLight<RedLight>>(P(42, 121), module, Wobbleweave::INTERNAL_CLOCK_LIGHT));
	addChild(createLightCentered<MediumLight<YellowLight>>(P(52, 121), module, Wobbleweave::BURST_LIGHT));
	addChild(createLightCentered<SmallLight<YellowLight>>(P(44.5f, 47), module, Wobbleweave::STEPPED_LIGHT));
}

void WobbleweaveWidget::appendContextMenu(Menu* menu) {
	Wobbleweave* module = dynamic_cast<Wobbleweave*>(this->module);
	if (!module)
		return;
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Wobbleweave"));
	menu->addChild(createIndexSubmenuItem("Wobble loop detector", {"Phase-frequency (always relocks)", "XOR (wild, can stall)"},
		[=]() { return module->engine.detector; },
		[=](size_t i) { module->engine.detector = (int) i; }));
	menu->addChild(createIndexSubmenuItem("S&H internal source", {"Wobble oscillator", "Smooth oscillator"},
		[=]() { return module->engine.sampleSource; },
		[=](size_t i) { module->engine.sampleSource = (int) i; }));
	menu->addChild(createIndexSubmenuItem("Burst rule", {"Wobble above Smooth", "Random runs"},
		[=]() { return module->engine.burstRule; },
		[=](size_t i) { module->engine.burstRule = (int) i; }));
	menu->addChild(createMenuItem("Reseed randomness", "", [=]() {
		module->reseedRequest.store(true);
	}));
}

} // namespace tapefield
