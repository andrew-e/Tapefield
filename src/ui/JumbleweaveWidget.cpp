#include "JumbleweaveWidget.hpp"

#include <cmath>

#include "../plugin.hpp"

namespace tapefield {
namespace {

Vec P(float x, float y) {
	return mm2px(Vec(x, y));
}

const NVGcolor kInk = nvgRGB(0xe8, 0xe4, 0xd8);
const NVGcolor kAmber = nvgRGB(0xe8, 0x9a, 0x52);
const NVGcolor kDim = nvgRGB(0x8f, 0xa8, 0xa8);
const NVGcolor kBlue = nvgRGB(0x5c, 0x9c, 0xf0);
const NVGcolor kGreen = nvgRGB(0x6c, 0xd8, 0x72);
const NVGcolor kRed = nvgRGB(0xe8, 0x5a, 0x52);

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
		nvgText(vg, mm2px(5.f), mm2px(6.f), "JUMBLEWEAVE", NULL);
		nvgFillColor(vg, nvgRGB(0xe8, 0xc9, 0x7a));
		nvgFontSize(vg, mm2px(1.55f));
		nvgText(vg, mm2px(5.f), mm2px(9.2f), "6 x 6 SIGNAL ROUTER", NULL);

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.4f));
		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		const float ys[6] = {30.f, 45.f, 60.f, 75.f, 90.f, 105.f};
		for (int i = 0; i < 6; ++i) {
			nvgText(vg, mm2px(7.5f), mm2px(ys[i] - 5.2f), string::f("%d", i + 1).c_str(), NULL);
			nvgText(vg, mm2px(53.5f), mm2px(ys[i] - 5.2f), string::f("%d", i + 1).c_str(), NULL);
		}

		nvgFillColor(vg, kInk);
		nvgFontSize(vg, mm2px(1.45f));
		nvgText(vg, mm2px(28.f), mm2px(28.5f), "ROTATE", NULL);
		nvgText(vg, mm2px(28.f), mm2px(60.5f), "BLEND", NULL);
		nvgText(vg, mm2px(28.f), mm2px(82.5f), "WILD", NULL);

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.2f));
		nvgText(vg, mm2px(16.f), mm2px(46.5f), "CV", NULL);
		nvgText(vg, mm2px(40.f), mm2px(46.5f), "CV", NULL);
		nvgText(vg, mm2px(16.f), mm2px(72.5f), "ROTATE", NULL);
		nvgText(vg, mm2px(40.f), mm2px(72.5f), "BLEND", NULL);
		nvgText(vg, mm2px(28.f), mm2px(112.5f), "WILD CV", NULL);

		nvgFillColor(vg, nvgRGB(0x5c, 0x9c, 0xf0));
		nvgText(vg, mm2px(28.f), mm2px(123.f), "BLUE = INPUT 1", NULL);
	}
};

struct RouterLed : Widget {
	Jumbleweave* module = nullptr;
	int index = 0;

	void circle(NVGcontext* vg, NVGcolor color) {
		nvgBeginPath(vg);
		nvgCircle(vg, box.size.x * 0.5f, box.size.y * 0.5f, mm2px(1.7f));
		nvgFillColor(vg, color);
		nvgFill(vg);
	}

	void draw(const DrawArgs& args) override {
		// Unlit body.
		circle(args.vg, nvgRGB(0x16, 0x24, 0x27));
		nvgStrokeColor(args.vg, nvgRGB(0x2c, 0x4a, 0x4e));
		nvgStrokeWidth(args.vg, 0.6f);
		nvgStroke(args.vg);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1 || !module)
			return;
		JumbleweaveSnapshot s;
		readSnapshot(module, s);
		// Additive colours: green for positive, red for negative (audio shows
		// both), blue added on the output that receives input 1.
		float pos = std::min(1.f, std::sqrt(std::max(0.f, s.status.outputPos[index])));
		float neg = std::min(1.f, std::sqrt(std::max(0.f, s.status.outputNeg[index])));
		float blue = s.status.primary == index ? 1.f : 0.f;
		if (pos < 0.05f)
			pos = 0.f;
		if (neg < 0.05f)
			neg = 0.f;
		float r = 0.91f * neg;
		float g = 0.85f * pos + 0.35f * neg + 0.45f * blue;
		float b = 0.45f * pos + 0.32f * neg + 0.94f * blue;
		float a = std::min(1.f, std::max(pos, std::max(neg, blue)));
		if (a <= 0.f)
			return;
		NVGcontext* vg = args.vg;
		nvgGlobalCompositeBlendFunc(vg, NVG_ONE, NVG_ONE_MINUS_SRC_COLOR);
		circle(vg, nvgRGBAf(std::min(1.f, r), std::min(1.f, g), std::min(1.f, b), a));
		// Halo.
		nvgBeginPath(vg);
		float rad = mm2px(1.7f);
		nvgCircle(vg, box.size.x * 0.5f, box.size.y * 0.5f, rad * 2.2f);
		NVGcolor c0 = nvgRGBAf(std::min(1.f, r), std::min(1.f, g), std::min(1.f, b), 0.25f * a);
		NVGcolor c1 = nvgRGBAf(0.f, 0.f, 0.f, 0.f);
		nvgFillPaint(vg, nvgRadialGradient(vg, box.size.x * 0.5f, box.size.y * 0.5f, rad, rad * 2.2f, c0, c1));
		nvgFill(vg);
	}
};

} // namespace

JumbleweaveWidget::JumbleweaveWidget(Jumbleweave* module) {
	this->module = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Jumbleweave.svg")));

	addChild(createWidgetCentered<ScrewSilver>(Vec(10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(10, box.size.y - 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, box.size.y - 10)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	const float ys[6] = {30.f, 45.f, 60.f, 75.f, 90.f, 105.f};
	for (int i = 0; i < 6; ++i) {
		addInput(createInputCentered<PJ301MPort>(P(7.5f, ys[i]), module, Jumbleweave::IN_1_INPUT + i));
		addOutput(createOutputCentered<PJ301MPort>(P(53.5f, ys[i]), module, Jumbleweave::OUT_1_OUTPUT + i));
		RouterLed* led = createWidget<RouterLed>(P(47.f, ys[i]) - Vec(mm2px(1.7f), mm2px(1.7f)));
		led->module = module;
		led->index = i;
		led->setSize(mm2px(Vec(3.4f, 3.4f)));
		addChild(led);
	}

	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 36.f), module, Jumbleweave::ROTATE_PARAM));
	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 68.f), module, Jumbleweave::BLEND_PARAM));
	addParam(createParamCentered<Trimpot>(P(16.f, 50.f), module, Jumbleweave::ROTATE_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(P(40.f, 50.f), module, Jumbleweave::BLEND_ATT_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(16.f, 64.f), module, Jumbleweave::ROTATE_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(40.f, 64.f), module, Jumbleweave::BLEND_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 90.f), module, Jumbleweave::WILD_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(28.f, 105.f), module, Jumbleweave::WILD_CV_INPUT));
}

void JumbleweaveWidget::appendContextMenu(Menu* menu) {
	Jumbleweave* m = dynamic_cast<Jumbleweave*>(this->module);
	if (!m)
		return;
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Routing"));
	menu->addChild(createIndexSubmenuItem("Rotate at zero Blend", {"Clean positions, short crossfades", "Continuous crossfade"},
		[=]() { return m->engine.cleanSteps ? 0 : 1; },
		[=](size_t i) { m->engine.cleanSteps = i == 0; }));
	menu->addChild(createMenuItem("Reset routing (1 to 1)", "", [=]() {
		// Undoable and smoothed, like turning the knobs by hand.
		history::ComplexAction* h = new history::ComplexAction;
		h->name = "reset routing";
		for (int id : {Jumbleweave::ROTATE_PARAM, Jumbleweave::BLEND_PARAM, Jumbleweave::WILD_PARAM}) {
			ParamQuantity* pq = m->getParamQuantity(id);
			history::ParamChange* a = new history::ParamChange;
			a->moduleId = m->id;
			a->paramId = id;
			a->oldValue = pq->getValue();
			// Wild does not default to zero, but a plain 1 to 1 routing needs it there.
			a->newValue = id == Jumbleweave::WILD_PARAM ? 0.f : pq->getDefaultValue();
			h->push(a);
			pq->setValue(a->newValue);
		}
		APP->history->push(h);
	}));
}

} // namespace tapefield
