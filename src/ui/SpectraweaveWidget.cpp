#include "SpectraweaveWidget.hpp"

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
		nvgFontSize(vg, mm2px(3.2f));
		nvgText(vg, mm2px(6.f), mm2px(7.4f), "SPECTRAWEAVE", NULL);
		nvgFillColor(vg, nvgRGB(0xe8, 0xc9, 0x7a));
		nvgFontSize(vg, mm2px(1.8f));
		nvgText(vg, mm2px(6.f), mm2px(10.8f), "DUAL SPECTRAL OSCILLATOR", NULL);

		nvgFontSize(vg, mm2px(1.7f));
		nvgFillColor(vg, kInk);
		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgText(vg, mm2px(8.f), mm2px(14.5f), "SIDE A", NULL);
		nvgText(vg, mm2px(164.f), mm2px(14.5f), "SIDE B", NULL);

		// Output labels.
		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.45f));
		const char* outA[4] = {"SINE", "SUB", "ODD", "EVEN"};
		const char* outB[4] = {"EVEN", "ODD", "SUB", "SINE"};
		float outX[4] = {10.f, 22.f, 34.f, 46.f};
		for (int i = 0; i < 4; ++i) {
			nvgText(vg, mm2px(outX[i]), mm2px(16.8f), outA[i], NULL);
			nvgText(vg, mm2px(126.f + (float) i * 12.f), mm2px(16.8f), outB[i], NULL);
		}

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.5f));
		const char* rowA[5][3] = {
			{"1V/OCT", "FREQ", "FINE"},
			{"SLIDE CV", "SLIDE", "ATT"},
			{"PART CV", "PARTIALS", "ATT"},
			{"FOCUS CV", "FOCUS", "ATT"},
			{"IN", "IN LEVEL", "CLOCK"}
		};
		float rowY[5] = {32.2f, 48.2f, 64.2f, 80.2f, 96.2f};
		for (int r = 0; r < 5; ++r) {
			for (int c = 0; c < 3; ++c) {
				float x = 10.f + (float) c * 18.f;
				nvgText(vg, mm2px(x), mm2px(rowY[r]), rowA[r][c], NULL);
				nvgText(vg, mm2px(162.f - (float) c * 18.f), mm2px(rowY[r]), rowA[r][c], NULL);
			}
		}

		nvgFontSize(vg, mm2px(1.6f));
		nvgFillColor(vg, kInk);
		nvgText(vg, mm2px(18.f), mm2px(121.5f), "SHIFT", NULL);
		nvgText(vg, mm2px(38.f), mm2px(121.5f), "MODE", NULL);
		nvgText(vg, mm2px(134.f), mm2px(121.5f), "MODE", NULL);
		nvgText(vg, mm2px(154.f), mm2px(121.5f), "SHIFT", NULL);

		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.45f));
		nvgText(vg, mm2px(86.f), mm2px(48.8f), "FM A  (B > A)", NULL);
		nvgText(vg, mm2px(86.f), mm2px(66.8f), "FM B  (A > B)", NULL);
		nvgText(vg, mm2px(86.f), mm2px(95.5f), "FOLLOW / SYNC", NULL);
		nvgText(vg, mm2px(86.f), mm2px(110.f), "HOLD SHIFT 2s: PLANAR", NULL);
	}
};

struct SpectralDisplay : Widget {
	Spectraweave* module = nullptr;

	void draw(const DrawArgs& args) override {
		SpectraweaveSnapshot s;
		if (module)
			readSnapshot(module, s);
		NVGcontext* vg = args.vg;
		float w = box.size.x;
		float h = box.size.y;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, 1.f, 1.f, w - 2.f, h - 2.f, mm2px(1.3f));
		nvgFillColor(vg, nvgRGB(0x07, 0x10, 0x13));
		nvgFill(vg);
		nvgStrokeColor(vg, nvgRGB(0x3f, 0x6f, 0x72));
		nvgStrokeWidth(vg, 1.f);
		nvgStroke(vg);

		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		nvgFontFaceId(vg, font->handle);
		nvgFontSize(vg, mm2px(1.35f));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
		nvgFillColor(vg, kDim);
		static const char* modeNames[4] = {"SAM", "SAO", "NOISE", "CHAOS"};
		nvgText(vg, mm2px(1.4f), mm2px(1.2f), modeNames[s.status.mode[0] & 3], NULL);
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
		nvgText(vg, w - mm2px(1.4f), mm2px(1.2f), modeNames[s.status.mode[1] & 3], NULL);

		// Sub/CV activity windows.
		float barW = mm2px(9.f);
		float barH = mm2px(1.1f);
		for (int side = 0; side < 2; ++side) {
			float bx = side == 0 ? mm2px(2.f) : w - mm2px(2.f) - barW;
			float by = mm2px(2.9f);
			nvgBeginPath(vg);
			nvgRect(vg, bx, by, barW, barH);
			nvgFillColor(vg, nvgRGB(0x12, 0x20, 0x24));
			nvgFill(vg);
			float v = std::max(0.f, std::min(1.f, s.status.subLevel[side]));
			nvgBeginPath(vg);
			nvgRect(vg, bx, by, barW * v, barH);
			nvgFillColor(vg, s.status.subIsCv[side] ? nvgRGB(0x8f, 0xb8, 0xc8) : (side == 0 ? kAmber : kCyan));
			nvgFill(vg);
		}

		float left = mm2px(2.f);
		float right = w - mm2px(2.f);
		float top = mm2px(4.4f);
		float bottom = h - mm2px(6.4f);
		float gw = right - left;
		float gh = bottom - top;

		// Grid.
		for (int i = 1; i < 4; ++i) {
			float y = top + gh * (float) i / 4.f;
			nvgBeginPath(vg);
			nvgMoveTo(vg, left, y);
			nvgLineTo(vg, right, y);
			nvgStrokeColor(vg, nvgRGB(0x18, 0x2d, 0x30));
			nvgStrokeWidth(vg, 0.5f);
			nvgStroke(vg);
		}
		for (int i = 1; i < 4; ++i) {
			float x = left + gw * (float) i / 4.f;
			nvgBeginPath(vg);
			nvgMoveTo(vg, x, top);
			nvgLineTo(vg, x, bottom);
			nvgStrokeColor(vg, nvgRGB(0x18, 0x2d, 0x30));
			nvgStrokeWidth(vg, 0.5f);
			nvgStroke(vg);
		}

		auto drawSpectrum = [&](int side, NVGcolor color) {
			nvgBeginPath(vg);
			for (int b = 0; b < SPECTRAL_DISPLAY_BINS; ++b) {
				float amp = std::max(0.f, std::min(1.f, s.status.spectrum[side][b]));
				float v = std::pow(amp, 0.35f);
				float x = left + gw * (float) b / (float) (SPECTRAL_DISPLAY_BINS - 1);
				float y = bottom - gh * v;
				if (b == 0)
					nvgMoveTo(vg, x, y);
				else
					nvgLineTo(vg, x, y);
			}
			nvgStrokeColor(vg, color);
			nvgStrokeWidth(vg, 1.3f);
			nvgStroke(vg);
		};
		drawSpectrum(0, kAmber);
		drawSpectrum(1, kCyan);

		// Array slot / recording / follow status.
		nvgFontSize(vg, mm2px(1.2f));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM);
		nvgFillColor(vg, kDim);
		nvgText(vg, mm2px(1.6f), h - mm2px(1.4f), string::f("A%02d B%02d", s.status.arraySlot[0] + 1, s.status.arraySlot[1] + 1).c_str(), NULL);

		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BOTTOM);
		if (s.status.recording[0] || s.status.recording[1]) {
			int side = s.status.recording[0] ? 0 : 1;
			nvgFillColor(vg, kRed);
			nvgText(vg, w - mm2px(1.6f), h - mm2px(1.4f), string::f("REC %d/%d", (int) (s.status.recordProgress[side] * 1024.f), 1024).c_str(), NULL);
		}
		else if (s.status.followMode == 1) {
			nvgFillColor(vg, kGreen);
			nvgText(vg, w - mm2px(1.6f), h - mm2px(1.4f), "FOLLOW", NULL);
		}
		else if (s.status.followMode == 2) {
			nvgFillColor(vg, kAmber);
			nvgText(vg, w - mm2px(1.6f), h - mm2px(1.4f), "SYNC", NULL);
		}
		else {
			nvgFillColor(vg, kDim);
			nvgText(vg, w - mm2px(1.6f), h - mm2px(1.4f), "FREE", NULL);
		}

		// Four mode/array LEDs just above the status line.
		float ledY = h - mm2px(5.2f);
		float ledR = mm2px(0.75f);
		auto drawLed = [&](float x, NVGcolor color, bool on) {
			nvgBeginPath(vg);
			nvgCircle(vg, x, ledY, ledR);
			nvgFillColor(vg, on ? color : nvgRGB(0x18, 0x24, 0x26));
			nvgFill(vg);
			nvgStrokeColor(vg, nvgRGB(0x2c, 0x44, 0x46));
			nvgStrokeWidth(vg, 0.5f);
			nvgStroke(vg);
		};
		if (s.slotDisplay) {
			for (int i = 0; i < 4; ++i) {
				int bit = (s.slotDisplayValue >> (3 - i)) & 1;
				drawLed(mm2px(30.f) + (float) i * mm2px(2.4f), bit ? kGreen : kRed, true);
			}
		}
		else {
			// Two LEDs per side: 00 for SAM/SAO, 01 for Noise, 10 for Chaos.
			int code[2] = {0, 0};
			for (int side = 0; side < 2; ++side) {
				if (s.status.mode[side] == SPECTRAL_NOISE)
					code[side] = 1;
				else if (s.status.mode[side] == SPECTRAL_CHAOS)
					code[side] = 2;
			}
			drawLed(mm2px(28.f), code[0] == 2 ? kGreen : (code[0] == 1 ? kRed : kDim), code[0] != 0);
			drawLed(mm2px(30.4f), code[0] == 1 ? kRed : (code[0] == 2 ? kDim : kDim), code[0] == 1);
			drawLed(mm2px(36.f), code[1] == 2 ? kGreen : (code[1] == 1 ? kRed : kDim), code[1] != 0);
			drawLed(mm2px(38.4f), code[1] == 1 ? kRed : kDim, code[1] == 1);
		}

		// Tuning beacon.
		float tx = w - mm2px(2.2f);
		float ty = ledY;
		nvgBeginPath(vg);
		nvgCircle(vg, tx, ty, mm2px(1.05f));
		nvgFillColor(vg, s.status.tuning == 1 ? kGreen : (s.status.tuning == 2 ? kRed : nvgRGB(0x18, 0x24, 0x26)));
		nvgFill(vg);
		nvgStrokeColor(vg, nvgRGB(0x2c, 0x44, 0x46));
		nvgStrokeWidth(vg, 0.5f);
		nvgStroke(vg);
	}
};

} // namespace

SpectraweaveWidget::SpectraweaveWidget(Spectraweave* module) {
	this->module = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Spectraweave.svg")));

	addChild(createWidget<ScrewSilver>(Vec(8, 8)));
	addChild(createWidget<ScrewSilver>(Vec(box.size.x - 8, 8)));
	addChild(createWidget<ScrewSilver>(Vec(8, box.size.y - 8)));
	addChild(createWidget<ScrewSilver>(Vec(box.size.x - 8, box.size.y - 8)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	SpectralDisplay* display = createWidget<SpectralDisplay>(P(64.f, 15.f));
	display->module = module;
	display->setSize(mm2px(Vec(44.f, 30.f)));
	addChild(display);

	const float outA[4] = {10.f, 22.f, 34.f, 46.f};
	const float outB[4] = {126.f, 138.f, 150.f, 162.f};
	addOutput(createOutputCentered<PJ301MPort>(P(outA[0], 23.f), module, Spectraweave::SINE_A_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outA[1], 23.f), module, Spectraweave::SUB_A_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outA[2], 23.f), module, Spectraweave::ODD_A_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outA[3], 23.f), module, Spectraweave::EVEN_A_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outB[0], 23.f), module, Spectraweave::EVEN_B_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outB[1], 23.f), module, Spectraweave::ODD_B_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outB[2], 23.f), module, Spectraweave::SUB_B_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(outB[3], 23.f), module, Spectraweave::SINE_B_OUTPUT));

	// Side A.
	addInput(createInputCentered<PJ301MPort>(P(10.f, 38.f), module, Spectraweave::VOCT_A_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 38.f), module, Spectraweave::FREQ_A_PARAM));
	addParam(createParamCentered<Trimpot>(P(46.f, 38.f), module, Spectraweave::FINE_A_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(10.f, 54.f), module, Spectraweave::SLIDE_CV_A_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 54.f), module, Spectraweave::SLIDE_A_PARAM));
	addParam(createParamCentered<Trimpot>(P(46.f, 54.f), module, Spectraweave::SLIDE_ATT_A_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(10.f, 70.f), module, Spectraweave::PARTIALS_CV_A_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 70.f), module, Spectraweave::PARTIALS_A_PARAM));
	addParam(createParamCentered<Trimpot>(P(46.f, 70.f), module, Spectraweave::PARTIALS_ATT_A_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(10.f, 86.f), module, Spectraweave::FOCUS_CV_A_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 86.f), module, Spectraweave::FOCUS_A_PARAM));
	addParam(createParamCentered<Trimpot>(P(46.f, 86.f), module, Spectraweave::FOCUS_ATT_A_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(10.f, 102.f), module, Spectraweave::IN_A_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(28.f, 102.f), module, Spectraweave::IN_A_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(46.f, 102.f), module, Spectraweave::CLOCK_A_INPUT));
	addParam(createParamCentered<VCVButton>(P(18.f, 116.f), module, Spectraweave::SHIFT_A_PARAM));
	addParam(createParamCentered<VCVButton>(P(38.f, 116.f), module, Spectraweave::MODE_A_PARAM));
	addChild(createLightCentered<MediumLight<YellowLight>>(P(18.f, 110.f), module, Spectraweave::SHIFT_A_LIGHT));
	addChild(createLightCentered<MediumLight<GreenLight>>(P(38.f, 110.f), module, Spectraweave::MODE_A_LIGHT));

	// Side B (mirrored).
	addInput(createInputCentered<PJ301MPort>(P(162.f, 38.f), module, Spectraweave::VOCT_B_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(144.f, 38.f), module, Spectraweave::FREQ_B_PARAM));
	addParam(createParamCentered<Trimpot>(P(126.f, 38.f), module, Spectraweave::FINE_B_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(162.f, 54.f), module, Spectraweave::SLIDE_CV_B_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(144.f, 54.f), module, Spectraweave::SLIDE_B_PARAM));
	addParam(createParamCentered<Trimpot>(P(126.f, 54.f), module, Spectraweave::SLIDE_ATT_B_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(162.f, 70.f), module, Spectraweave::PARTIALS_CV_B_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(144.f, 70.f), module, Spectraweave::PARTIALS_B_PARAM));
	addParam(createParamCentered<Trimpot>(P(126.f, 70.f), module, Spectraweave::PARTIALS_ATT_B_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(162.f, 86.f), module, Spectraweave::FOCUS_CV_B_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(144.f, 86.f), module, Spectraweave::FOCUS_B_PARAM));
	addParam(createParamCentered<Trimpot>(P(126.f, 86.f), module, Spectraweave::FOCUS_ATT_B_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(162.f, 102.f), module, Spectraweave::IN_B_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(144.f, 102.f), module, Spectraweave::IN_B_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(126.f, 102.f), module, Spectraweave::CLOCK_B_INPUT));
	addParam(createParamCentered<VCVButton>(P(134.f, 116.f), module, Spectraweave::MODE_B_PARAM));
	addParam(createParamCentered<VCVButton>(P(154.f, 116.f), module, Spectraweave::SHIFT_B_PARAM));
	addChild(createLightCentered<MediumLight<GreenLight>>(P(134.f, 110.f), module, Spectraweave::MODE_B_LIGHT));
	addChild(createLightCentered<MediumLight<YellowLight>>(P(154.f, 110.f), module, Spectraweave::SHIFT_B_LIGHT));

	// Centre FM bus.
	addParam(createParamCentered<RoundBlackKnob>(P(74.f, 56.f), module, Spectraweave::FM_A_PARAM));
	addParam(createParamCentered<Trimpot>(P(88.f, 53.5f), module, Spectraweave::FM_A_ATT_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(101.f, 56.f), module, Spectraweave::FM_A_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(74.f, 74.f), module, Spectraweave::FM_B_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(90.f, 74.f), module, Spectraweave::FM_B_CV_INPUT));
	addParam(createParamCentered<VCVButton>(P(74.f, 92.f), module, Spectraweave::FOLLOW_PARAM));
	addChild(createLightCentered<MediumLight<GreenLight>>(P(86.f, 92.f), module, Spectraweave::FOLLOW_LIGHT));
}

void SpectraweaveWidget::appendContextMenu(Menu* menu) {
	Spectraweave* m = dynamic_cast<Spectraweave*>(this->module);
	if (!m)
		return;
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Spectraweave"));

	for (int side = 0; side < 2; ++side) {
		std::string name = side == 0 ? "Side A" : "Side B";
		menu->addChild(createSubmenuItem(name, "", [=](Menu* sub) {
			sub->addChild(createIndexSubmenuItem("Mode", {"SAM", "SAO", "Noise", "Chaos"},
				[=]() { return (size_t) m->engine.mode[side]; },
				[=](size_t i) { m->engine.stopRecording(side); m->engine.mode[side] = (int) i; }));
			std::vector<std::string> slots;
			for (int i = 0; i < SPECTRAL_SLOTS; ++i)
				slots.push_back(string::f("Slot %02d", i + 1));
			sub->addChild(createIndexSubmenuItem("Array slot", slots,
				[=]() { return (size_t) m->engine.arraySlot[side]; },
				[=](size_t i) { m->engine.stopRecording(side); m->engine.arraySlot[side] = (int) i; m->showSlot(side); }));
			sub->addChild(createMenuItem(m->engine.isRecording(side) ? "Stop array recording" : "Create array", "", [=]() {
				m->startStopRecording(side);
			}, m->engine.mode[side] != SPECTRAL_SAM));
			sub->addChild(createMenuItem("Delete current array", "", [=]() {
				m->deleteArrayFile(side, m->engine.arraySlot[side]);
			}));
			sub->addChild(createCheckMenuItem("Low frequency", "", [=]() { return m->engine.lowFreq[side]; }, [=]() {
				m->toggleLowFreq(side);
			}, m->engine.mode[side] == SPECTRAL_SAM));
			sub->addChild(createCheckMenuItem("Planar array modulation", "", [=]() { return m->engine.planar[side]; }, [=]() {
				m->togglePlanar(side);
			}, m->engine.mode[side] != SPECTRAL_SAO));
			sub->addChild(createIndexSubmenuItem("Sub/CV output",
				{"Auto (EF in SAM, sub in SAO)", "Sub oscillator", "Stepped random", "Smooth random", "Triangle LFO", "Ramp LFO"},
				[=]() { return (size_t) m->engine.subMode[side]; },
				[=](size_t i) { m->engine.subMode[side] = (int) i; }));
			sub->addChild(createCheckMenuItem("SAM auto: sub oscillator instead of envelope follower", "",
				[=]() { return m->engine.samSub[side]; },
				[=]() { m->engine.samSub[side] = !m->engine.samSub[side]; },
				m->engine.mode[side] != SPECTRAL_SAM));
		}));
	}

	menu->addChild(createIndexSubmenuItem("Follow / Sync", {"Off", "Follow", "Sync"},
		[=]() { return (size_t) m->engine.followMode; },
		[=](size_t i) { m->engine.followMode = (int) i; }));
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuItem("Save arrays now", "", [=]() { m->saveArrays(); }));
	menu->addChild(createMenuItem("Reload arrays from disk", "", [=]() { m->loadArrays(); }));
	menu->addChild(createMenuItem("Reseed random CV", "", [=]() { m->engine.seed(random::u32() | 1u); }));
	menu->addChild(createMenuItem("Delete all user arrays", "", [=]() {
		for (int s = 0; s < 2; ++s)
			for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot)
				m->deleteArrayFile(s, slot);
	}));
	menu->addChild(createMenuLabel(string::f("Arrays: %s", asset::user("Spectraweave").c_str())));
}

} // namespace tapefield
