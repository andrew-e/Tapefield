#include "QuadfilterweaveWidget.hpp"

#include <cmath>

#include "../plugin.hpp"

namespace tapefield {
namespace {

Vec P(float x, float y) {
	return mm2px(Vec(x, y));
}

const NVGcolor kInk = nvgRGB(0xe8, 0xe4, 0xd8);
const NVGcolor kAmber = nvgRGB(0xe8, 0x9a, 0x52);
const NVGcolor kCyan = nvgRGB(0x5c, 0xc8, 0xc0);
const NVGcolor kDim = nvgRGB(0x8f, 0xa8, 0xa8);
const NVGcolor kGreen = nvgRGB(0x6c, 0xd8, 0x72);

struct PanelLabels : Widget {
	void draw(const DrawArgs& args) override {
		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		NVGcontext* vg = args.vg;
		nvgFontFaceId(vg, font->handle);

		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, kAmber);
		nvgFontSize(vg, mm2px(3.2f));
		nvgText(vg, mm2px(5.f), mm2px(8.f), "QUADFILTERWEAVE", NULL);
		nvgFillColor(vg, nvgRGB(0xe8, 0xc9, 0x7a));
		nvgFontSize(vg, mm2px(1.55f));
		nvgText(vg, mm2px(5.f), mm2px(11.4f), "FOUR-CORE STEREO FILTER", NULL);

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.35f));
		const char* outLabels[8] = {"LP L", "LP R", "BP L", "BP R", "HP L", "HP R", "PK L", "PK R"};
		float outX[2] = {84.f, 94.f};
		float outY[4] = {22.5f, 36.f, 49.5f, 63.f};
		for (int r = 0; r < 4; ++r) {
			for (int c = 0; c < 2; ++c) {
				nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
				nvgText(vg, mm2px(outX[c]), mm2px(outY[r] - 6.2f), outLabels[r * 2 + c], NULL);
			}
		}

		auto text = [&](float x, float y, const char* t) {
			nvgText(vg, mm2px(x), mm2px(y), t, NULL);
		};
		text(8.5f, 16.3f, "IN L");
		text(19.f, 16.3f, "IN R");
		text(8.5f, 55.9f, "ACC A");
		text(19.f, 55.9f, "ACC B");

		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, kInk);
		nvgFontSize(vg, mm2px(1.7f));
		text(40.f, 16.3f, "LEVEL");
		text(37.5f, 50.8f, "FREQ");
		text(14.f, 75.6f, "RES");
		text(63.f, 75.6f, "WILD");
		text(14.f, 95.6f, "SPREAD L");
		text(63.f, 95.6f, "SPREAD R");

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.4f));
		text(51.5f, 16.3f, "CV");
		text(53.5f, 55.9f, "AMOUNT");
		text(62.8f, 55.9f, "CV 1");
		text(72.8f, 55.9f, "CV 2");
		text(26.5f, 76.f, "AMOUNT");
		text(38.f, 76.f, "CV");
		text(75.5f, 76.f, "CV");
		text(26.5f, 96.f, "AMOUNT");
		text(38.f, 96.f, "CV");
		text(75.5f, 96.f, "AMOUNT");
		text(87.f, 96.f, "CV");

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.15f));
		nvgText(vg, mm2px(52.f), mm2px(124.f), "RES ZERO AT 9:00   /   NEGATIVE RESONANCE CCW", NULL);
	}
};

struct FilterDisplay : Widget {
	Quadfilterweave* module = nullptr;

	void draw(const DrawArgs& args) override {
		QuadfilterweaveSnapshot s;
		if (module)
			readSnapshot(module, s);
		NVGcontext* vg = args.vg;
		float w = box.size.x;
		float h = box.size.y;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, 1.f, 1.f, w - 2.f, h - 2.f, mm2px(1.2f));
		nvgFillColor(vg, nvgRGB(0x07, 0x10, 0x13));
		nvgFill(vg);
		nvgStrokeColor(vg, nvgRGB(0x3f, 0x6f, 0x72));
		nvgStrokeWidth(vg, 1.f);
		nvgStroke(vg);

		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		nvgFontFaceId(vg, font->handle);
		nvgFontSize(vg, mm2px(1.25f));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
		nvgFillColor(vg, kDim);
		nvgText(vg, mm2px(1.5f), mm2px(1.2f), "FOUR PEAKS", NULL);
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
		nvgFillColor(vg, s.status.oversample > 1 ? kGreen : kDim);
		nvgText(vg, w - mm2px(1.5f), mm2px(1.2f), string::f("%dx", s.status.oversample).c_str(), NULL);

		float left = mm2px(2.f);
		float right = w - mm2px(2.f);
		float top = mm2px(4.2f);
		float bottom = h - mm2px(5.2f);
		float gw = right - left;
		float gh = bottom - top;

		for (int i = 1; i < 4; ++i) {
			float y = top + gh * (float) i / 4.f;
			nvgBeginPath(vg);
			nvgMoveTo(vg, left, y);
			nvgLineTo(vg, right, y);
			nvgStrokeColor(vg, nvgRGB(0x18, 0x2d, 0x30));
			nvgStrokeWidth(vg, 0.5f);
			nvgStroke(vg);
		}

		float maxMag = 1e-3f;
		for (int side = 0; side < 2; ++side)
			for (int b = 0; b < QUAD_BINS; ++b)
				maxMag = std::max(maxMag, s.status.lpResponse[side][b]);

		auto drawResponse = [&](int side, NVGcolor color) {
			nvgBeginPath(vg);
			for (int b = 0; b < QUAD_BINS; ++b) {
				float mag = s.status.lpResponse[side][b] / maxMag;
				float v = 1.f - std::exp(-mag * 2.2f);
				float x = left + gw * (float) b / (float) (QUAD_BINS - 1);
				float y = bottom - gh * v;
				if (b == 0)
					nvgMoveTo(vg, x, y);
				else
					nvgLineTo(vg, x, y);
			}
			nvgStrokeColor(vg, color);
			nvgStrokeWidth(vg, 1.2f);
			nvgStroke(vg);
		};
		drawResponse(0, kAmber);
		drawResponse(1, kCyan);

		for (int i = 0; i < QUAD_CORES; ++i) {
			float f = std::max(20.f, std::min(20000.f, s.status.peakHz[i]));
			float x = left + gw * std::log(f / 20.f) / std::log(1000.f);
			nvgBeginPath(vg);
			nvgMoveTo(vg, x, top);
			nvgLineTo(vg, x, bottom);
			nvgStrokeColor(vg, (i < 2) ? nvgRGB(0x7a, 0x55, 0x2e) : nvgRGB(0x2e, 0x6a, 0x68));
			nvgStrokeWidth(vg, 0.7f);
			nvgStroke(vg);
		}

		nvgFontSize(vg, mm2px(1.15f));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM);
		nvgFillColor(vg, kDim);
		nvgText(vg, mm2px(1.5f), h - mm2px(1.2f), string::f("RES %d  SPR %d/%d  GAIN %.1f", (int) (s.status.q * 100.f), (int) (s.status.spreadL * 100.f), (int) (s.status.spreadR * 100.f), s.status.levelGain).c_str(), NULL);
	}
};

} // namespace

QuadfilterweaveWidget::QuadfilterweaveWidget(Quadfilterweave* module) {
	this->module = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Quadfilterweave.svg")));

	addChild(createWidgetCentered<ScrewSilver>(Vec(10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(10, box.size.y - 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, box.size.y - 10)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	FilterDisplay* display = createWidget<FilterDisplay>(P(4.f, 29.6f));
	display->module = module;
	display->setSize(mm2px(Vec(73.4f, 18.f)));
	addChild(display);

	// In and Level across the top, in line with the first pair of outputs.
	addInput(createInputCentered<PJ301MPort>(P(8.5f, 22.5f), module, Quadfilterweave::IN_L_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(19.f, 22.5f), module, Quadfilterweave::IN_R_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(40.f, 22.5f), module, Quadfilterweave::LEVEL_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(51.5f, 22.5f), module, Quadfilterweave::LEVEL_CV_INPUT));

	// Every knob with its CV amount and CV input beside it.
	addInput(createInputCentered<PJ301MPort>(P(8.5f, 62.f), module, Quadfilterweave::ACCENT_A_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(19.f, 62.f), module, Quadfilterweave::ACCENT_B_INPUT));
	addParam(createParamCentered<RoundHugeBlackKnob>(P(37.5f, 62.f), module, Quadfilterweave::FREQ_PARAM));
	addParam(createParamCentered<Trimpot>(P(53.5f, 62.f), module, Quadfilterweave::FREQ1_ATT_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(62.8f, 62.f), module, Quadfilterweave::FREQ1_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(72.8f, 62.f), module, Quadfilterweave::FREQ2_CV_INPUT));

	addParam(createParamCentered<RoundBlackKnob>(P(14.f, 82.5f), module, Quadfilterweave::Q_PARAM));
	addParam(createParamCentered<Trimpot>(P(26.5f, 82.5f), module, Quadfilterweave::Q_ATT_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(38.f, 82.5f), module, Quadfilterweave::Q_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(63.f, 82.5f), module, Quadfilterweave::WILD_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(75.5f, 82.5f), module, Quadfilterweave::WILD_CV_INPUT));

	addParam(createParamCentered<RoundBlackKnob>(P(14.f, 102.5f), module, Quadfilterweave::SPREAD_L_PARAM));
	addParam(createParamCentered<Trimpot>(P(26.5f, 102.5f), module, Quadfilterweave::SPREAD_L_ATT_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(38.f, 102.5f), module, Quadfilterweave::SPREAD_L_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(63.f, 102.5f), module, Quadfilterweave::SPREAD_R_PARAM));
	addParam(createParamCentered<Trimpot>(P(75.5f, 102.5f), module, Quadfilterweave::SPREAD_R_ATT_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(87.f, 102.5f), module, Quadfilterweave::SPREAD_R_CV_INPUT));

	const float outX[2] = {84.f, 94.f};
	const float outY[4] = {22.5f, 36.f, 49.5f, 63.f};
	addOutput(createOutputCentered<PJ301MPort>(P(outX[0], outY[0]), module, Quadfilterweave::LP_L_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outX[1], outY[0]), module, Quadfilterweave::LP_R_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outX[0], outY[1]), module, Quadfilterweave::BP_L_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outX[1], outY[1]), module, Quadfilterweave::BP_R_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outX[0], outY[2]), module, Quadfilterweave::HP_L_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outX[1], outY[2]), module, Quadfilterweave::HP_R_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outX[0], outY[3]), module, Quadfilterweave::PK_L_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outX[1], outY[3]), module, Quadfilterweave::PK_R_OUTPUT));
}

void QuadfilterweaveWidget::appendContextMenu(Menu* menu) {
	Quadfilterweave* m = dynamic_cast<Quadfilterweave*>(this->module);
	if (!m)
		return;
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Filter"));
	menu->addChild(createIndexSubmenuItem("Accent inputs",
		{"Switch, ping and sweep", "Sweep only", "Switch only", "Off"},
		[=]() { return (size_t) m->accentModel.load(); },
		[=](size_t i) { m->accentModel = (int) i; }));
	menu->addChild(createIndexSubmenuItem("Oversampling", {"Off", "2x", "4x"},
		[=]() {
			int os = m->oversample.load();
			return (size_t) (os >= 4 ? 2 : (os >= 2 ? 1 : 0));
		},
		[=](size_t i) { m->oversample = i == 2 ? 4 : (i == 1 ? 2 : 1); }));
}

} // namespace tapefield
