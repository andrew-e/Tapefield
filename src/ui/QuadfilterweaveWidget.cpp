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
		nvgFontSize(vg, mm2px(2.7f));
		nvgText(vg, mm2px(5.f), mm2px(5.8f), "QUADFILTERWEAVE", NULL);
		nvgFillColor(vg, nvgRGB(0xe8, 0xc9, 0x7a));
		nvgFontSize(vg, mm2px(1.55f));
		nvgText(vg, mm2px(5.f), mm2px(8.8f), "FOUR-CORE STEREO FILTER", NULL);

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.35f));
		const char* outLabels[8] = {"LP L", "LP R", "BP L", "BP R", "HP L", "HP R", "PK L", "PK R"};
		float outX[2] = {84.f, 94.f};
		float outY[4] = {20.f, 34.f, 48.f, 62.f};
		for (int r = 0; r < 4; ++r) {
			for (int c = 0; c < 2; ++c) {
				nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM);
				nvgText(vg, mm2px(outX[c]), mm2px(outY[r] - 4.8f), outLabels[r * 2 + c], NULL);
			}
		}

		const char* inLabels[8] = {"L", "R", "LVL", "F1", "F2", "RES", "SL", "SR"};
		float inY[8] = {36.f, 46.f, 56.f, 66.f, 76.f, 86.f, 96.f, 106.f};
		nvgFontSize(vg, mm2px(1.25f));
		for (int i = 0; i < 8; ++i) {
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
			nvgText(vg, mm2px(14.5f), mm2px(inY[i]), inLabels[i], NULL);
		}

		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, kInk);
		nvgFontSize(vg, mm2px(1.5f));
		nvgText(vg, mm2px(26.f), mm2px(41.f), "LEVEL", NULL);
		nvgText(vg, mm2px(52.f), mm2px(35.8f), "FREQ", NULL);
		nvgText(vg, mm2px(72.f), mm2px(41.f), "RES", NULL);
		nvgText(vg, mm2px(32.f), mm2px(85.5f), "SPREAD L", NULL);
		nvgText(vg, mm2px(72.f), mm2px(85.5f), "SPREAD R", NULL);
		nvgText(vg, mm2px(91.f), mm2px(85.5f), "WILD", NULL);

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.2f));
		nvgText(vg, mm2px(44.f), mm2px(67.5f), "F1", NULL);
		nvgText(vg, mm2px(76.f), mm2px(67.5f), "RES", NULL);
		nvgText(vg, mm2px(20.f), mm2px(95.5f), "SL", NULL);
		nvgText(vg, mm2px(80.f), mm2px(95.5f), "SR", NULL);
		nvgText(vg, mm2px(91.f), mm2px(90.8f), "CV", NULL);

		nvgFillColor(vg, kAmber);
		nvgFontSize(vg, mm2px(1.35f));
		nvgText(vg, mm2px(40.f), mm2px(118.f), "ACC A", NULL);
		nvgText(vg, mm2px(64.f), mm2px(118.f), "ACC B", NULL);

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

	FilterDisplay* display = createWidget<FilterDisplay>(P(24.f, 10.f));
	display->module = module;
	display->setSize(mm2px(Vec(54.f, 22.f)));
	addChild(display);

	addInput(createInputCentered<PJ301MPort>(P(9.f, 36.f), module, Quadfilterweave::IN_L_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(9.f, 46.f), module, Quadfilterweave::IN_R_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(9.f, 56.f), module, Quadfilterweave::LEVEL_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(9.f, 66.f), module, Quadfilterweave::FREQ1_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(9.f, 76.f), module, Quadfilterweave::FREQ2_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(9.f, 86.f), module, Quadfilterweave::Q_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(9.f, 96.f), module, Quadfilterweave::SPREAD_L_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(9.f, 106.f), module, Quadfilterweave::SPREAD_R_CV_INPUT));

	addInput(createInputCentered<PJ301MPort>(P(40.f, 112.f), module, Quadfilterweave::ACCENT_A_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(64.f, 112.f), module, Quadfilterweave::ACCENT_B_INPUT));

	addParam(createParamCentered<RoundBlackKnob>(P(26.f, 48.f), module, Quadfilterweave::LEVEL_PARAM));
	addParam(createParamCentered<RoundHugeBlackKnob>(P(52.f, 48.f), module, Quadfilterweave::FREQ_PARAM));
	addParam(createParamCentered<RoundBlackKnob>(P(72.f, 48.f), module, Quadfilterweave::Q_PARAM));
	addParam(createParamCentered<RoundBlackKnob>(P(32.f, 78.f), module, Quadfilterweave::SPREAD_L_PARAM));
	addParam(createParamCentered<RoundBlackKnob>(P(72.f, 78.f), module, Quadfilterweave::SPREAD_R_PARAM));
	addParam(createParamCentered<RoundBlackKnob>(P(91.f, 78.f), module, Quadfilterweave::WILD_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(91.f, 96.5f), module, Quadfilterweave::WILD_CV_INPUT));
	addParam(createParamCentered<Trimpot>(P(44.f, 64.f), module, Quadfilterweave::FREQ1_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(P(76.f, 64.f), module, Quadfilterweave::Q_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(P(20.f, 92.f), module, Quadfilterweave::SPREAD_L_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(P(80.f, 92.f), module, Quadfilterweave::SPREAD_R_ATT_PARAM));

	const float outX[2] = {84.f, 94.f};
	const float outY[4] = {20.f, 34.f, 48.f, 62.f};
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
