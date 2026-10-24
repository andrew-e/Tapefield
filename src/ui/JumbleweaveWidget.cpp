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
		nvgText(vg, mm2px(28.f), mm2px(60.5f), "RADIATE", NULL);

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.2f));
		nvgText(vg, mm2px(16.f), mm2px(46.5f), "CV", NULL);
		nvgText(vg, mm2px(40.f), mm2px(46.5f), "CV", NULL);
		nvgText(vg, mm2px(16.f), mm2px(72.5f), "ROTATE", NULL);
		nvgText(vg, mm2px(40.f), mm2px(72.5f), "RADIATE", NULL);

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.3f));
		nvgText(vg, mm2px(28.f), mm2px(118.f), "1:6      6:1      6:6", NULL);
		nvgFillColor(vg, nvgRGB(0x5c, 0x9c, 0xf0));
		nvgText(vg, mm2px(28.f), mm2px(123.f), "BLUE = INPUT 1", NULL);
	}
};

struct JumblerLed : Widget {
	Jumbleweave* module = nullptr;
	int index = 0;

	void draw(const DrawArgs& args) override {
		JumbleweaveSnapshot s;
		if (module)
			readSnapshot(module, s);
		NVGcontext* vg = args.vg;
		float r = mm2px(1.7f);
		NVGcolor color = nvgRGB(0x16, 0x24, 0x27);
		if (s.status.primary == index) {
			color = kBlue;
		}
		else if (s.status.outputLevel[index] > 0.003f && s.status.outputSign[index] != 0) {
			float b = std::min(1.f, std::sqrt(s.status.outputLevel[index]));
			if (s.status.outputSign[index] > 0)
				color = nvgRGBAf(0.42f * b, 0.85f * b, 0.45f * b, 1.f);
			else
				color = nvgRGBAf(0.91f * b, 0.35f * b, 0.32f * b, 1.f);
		}
		nvgBeginPath(vg);
		nvgCircle(vg, box.size.x * 0.5f, box.size.y * 0.5f, r);
		nvgFillColor(vg, color);
		nvgFill(vg);
		nvgStrokeColor(vg, nvgRGB(0x2c, 0x4a, 0x4e));
		nvgStrokeWidth(vg, 0.6f);
		nvgStroke(vg);
	}
};

} // namespace

JumbleweaveWidget::JumbleweaveWidget(Jumbleweave* module) {
	this->module = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Jumbleweave.svg")));

	addChild(createWidget<ScrewSilver>(Vec(8, 8)));
	addChild(createWidget<ScrewSilver>(Vec(box.size.x - 8, 8)));
	addChild(createWidget<ScrewSilver>(Vec(8, box.size.y - 8)));
	addChild(createWidget<ScrewSilver>(Vec(box.size.x - 8, box.size.y - 8)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	const float ys[6] = {30.f, 45.f, 60.f, 75.f, 90.f, 105.f};
	for (int i = 0; i < 6; ++i) {
		addInput(createInputCentered<PJ301MPort>(P(7.5f, ys[i]), module, Jumbleweave::IN_1_INPUT + i));
		addOutput(createOutputCentered<PJ301MPort>(P(53.5f, ys[i]), module, Jumbleweave::OUT_1_OUTPUT + i));
		JumblerLed* led = createWidget<JumblerLed>(P(47.f, ys[i]) - Vec(mm2px(1.7f), mm2px(1.7f)));
		led->module = module;
		led->index = i;
		led->setSize(mm2px(Vec(3.4f, 3.4f)));
		addChild(led);
	}

	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 36.f), module, Jumbleweave::ROTATE_PARAM));
	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 68.f), module, Jumbleweave::RADIATE_PARAM));
	addParam(createParamCentered<Trimpot>(P(16.f, 50.f), module, Jumbleweave::ROTATE_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(P(40.f, 50.f), module, Jumbleweave::RADIATE_ATT_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(16.f, 64.f), module, Jumbleweave::ROTATE_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(40.f, 64.f), module, Jumbleweave::RADIATE_CV_INPUT));
}

void JumbleweaveWidget::appendContextMenu(Menu* menu) {
	Jumbleweave* m = dynamic_cast<Jumbleweave*>(this->module);
	if (!m)
		return;
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Jumbleweave"));
	menu->addChild(createMenuItem("Reset routing (1 to 1)", "", [=]() {
		m->params[Jumbleweave::ROTATE_PARAM].setValue(0.f);
		m->params[Jumbleweave::RADIATE_PARAM].setValue(0.f);
		m->params[Jumbleweave::ROTATE_ATT_PARAM].setValue(0.f);
		m->params[Jumbleweave::RADIATE_ATT_PARAM].setValue(0.f);
	}));
	menu->addChild(createMenuLabel("Rotate noon is 1 to 1; full extremes turn all outputs off."));
}

} // namespace tapefield
