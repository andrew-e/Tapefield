#include "SpectraweaveWidget.hpp"

#include <cmath>

#include "../plugin.hpp"

namespace tapefield {
namespace {

// Panel geometry (mm). Side A sits above the shared FM/Follow band and
// Side B below it; both sides read left to right in the same order.
const float kSideY[2] = {1.5f, 70.f};
const float kColX[5] = {12.f, 31.f, 50.f, 69.f, 88.f}; // Freq, Slide, Partials, Focus, In
const float kLabelY = 15.f;
const float kKnobY = 21.5f;
const float kTrimY = 31.f;
const float kJackLabelY = 36.6f;
const float kJackY = 42.4f;
const float kModeX = 112.f;
const float kShiftX = 129.f;
const float kLightDX = 5.6f;
const float kClockX = 148.f;
const float kOutX[4] = {112.f, 124.f, 136.f, 148.f}; // Sine, Sub, Odd, Even
const float kFmKnobX = 93.f;
const float kFmTrimX = 106.f;
const float kFmJackX = 119.f;
const float kFmY[2] = {59.5f, 74.f};
const float kFmLabelY[2] = {53.3f, 67.4f};
const float kFollowX = 136.f;
const float kIntervalX = 153.f;
const float kWildX = 138.f;
const float kWildCvX = 153.f;

Vec P(float x, float y) {
	return mm2px(Vec(x, y));
}

const NVGcolor kInk = nvgRGB(0xe8, 0xe4, 0xd8);
const NVGcolor kAmber = nvgRGB(0xe8, 0x9a, 0x52);
const NVGcolor kCyan = nvgRGB(0x5c, 0xc8, 0xc0);
const NVGcolor kDim = nvgRGB(0x8f, 0xa8, 0xa8);
const NVGcolor kFaint = nvgRGB(0x5f, 0x7a, 0x7a);
const NVGcolor kGreen = nvgRGB(0x6c, 0xd8, 0x72);
const NVGcolor kRed = nvgRGB(0xe8, 0x5a, 0x52);

const char* kModeNames[SPECTRAL_NUM_MODES] = {"LIVE", "ARRAY", "NOISE", "CHAOS"};
const char* kSubNames[SPECTRAL_NUM_SUB_MODES] = {"AUTO", "SUB", "STEP", "SMOOTH", "TRI", "RAMP"};

std::shared_ptr<Font> panelFont() {
	return APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
}

struct PanelLabels : Widget {
	void text(NVGcontext* vg, float x, float y, const char* s) {
		nvgText(vg, mm2px(x), mm2px(y), s, NULL);
	}

	void draw(const DrawArgs& args) override {
		std::shared_ptr<Font> font = panelFont();
		if (!font)
			return;
		NVGcontext* vg = args.vg;
		nvgFontFaceId(vg, font->handle);

		// Title.
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, kAmber);
		nvgFontSize(vg, mm2px(3.2f));
		text(vg, 9.5f, 6.4f, "SPECTRAWEAVE");
		nvgFillColor(vg, nvgRGB(0xe8, 0xc9, 0x7a));
		nvgFontSize(vg, mm2px(1.8f));
		text(vg, 50.f, 6.6f, "DUAL SPECTRAL OSCILLATOR");

		for (int side = 0; side < 2; ++side) {
			const float oy = kSideY[side];
			// Side tag.
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgFillColor(vg, side == 0 ? kAmber : kCyan);
			nvgFontSize(vg, mm2px(3.4f));
			text(vg, 4.4f, oy + 29.f, side == 0 ? "A" : "B");

			// Knobs.
			nvgFillColor(vg, kInk);
			nvgFontSize(vg, mm2px(1.6f));
			const char* knobs[5] = {"FREQUENCY", "SLIDE", "PARTIALS", "FOCUS", "IN"};
			for (int i = 0; i < 5; ++i)
				text(vg, kColX[i], oy + kLabelY, knobs[i]);
			text(vg, kModeX, oy + kLabelY, "MODE");
			text(vg, kShiftX, oy + kLabelY, "SHIFT");
			text(vg, kClockX, oy + kLabelY, "CLOCK");

			// Trims.
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
			nvgFillColor(vg, kDim);
			nvgFontSize(vg, mm2px(1.35f));
			text(vg, kColX[0] + 4.2f, oy + kTrimY, "FINE");
			for (int i = 1; i < 4; ++i)
				text(vg, kColX[i] + 4.2f, oy + kTrimY, "CV AMT");

			// Gesture hints.
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgFillColor(vg, kFaint);
			nvgFontSize(vg, mm2px(1.25f));
			text(vg, 130.f, oy + 29.6f, "SHIFT+MODE: CAPTURE / LOW FREQ");
			text(vg, 130.f, oy + 32.2f, "SHIFT+FOLLOW: SUB/CV OUTPUT");

			// Jacks.
			nvgFillColor(vg, kDim);
			nvgFontSize(vg, mm2px(1.45f));
			const char* jacks[5] = {"V/OCT", "SLIDE", "PARTIALS", "FOCUS", "IN"};
			for (int i = 0; i < 5; ++i)
				text(vg, kColX[i], oy + kJackLabelY, jacks[i]);
			nvgFillColor(vg, kInk);
			const char* outs[4] = {"SINE", "SUB/CV", "ODD", "EVEN"};
			for (int i = 0; i < 4; ++i)
				text(vg, kOutX[i], oy + kJackLabelY, outs[i]);
		}

		// Shared band.
		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, kInk);
		nvgFontSize(vg, mm2px(1.6f));
		text(vg, kFmKnobX, kFmLabelY[0], "FM A (B>A)");
		text(vg, kFmKnobX, kFmLabelY[1], "FM B (A>B)");
		text(vg, kFollowX + 2.8f, kFmLabelY[0], "FOLLOW");
		text(vg, kWildX, kFmLabelY[1], "WILD");
		nvgFillColor(vg, kDim);
		nvgFontSize(vg, mm2px(1.45f));
		text(vg, kFmTrimX, kFmLabelY[0], "CV AMT");
		text(vg, kFmJackX, kFmLabelY[0], "CV");
		text(vg, kFmJackX, kFmLabelY[1], "CV");
		text(vg, kIntervalX, kFmLabelY[0], "INTERVAL");
		text(vg, kWildCvX, kFmLabelY[1], "CV");
	}
};

struct SpectralDisplay : Widget {
	Spectraweave* module = nullptr;

	void draw(const DrawArgs& args) override {
		SpectraweaveSnapshot s;
		if (module)
			readSnapshot(module, s);
		NVGcontext* vg = args.vg;
		const float w = box.size.x;
		const float h = box.size.y;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, 1.f, 1.f, w - 2.f, h - 2.f, mm2px(1.3f));
		nvgFillColor(vg, nvgRGB(0x07, 0x10, 0x13));
		nvgFill(vg);
		nvgStrokeColor(vg, nvgRGB(0x3f, 0x6f, 0x72));
		nvgStrokeWidth(vg, 1.f);
		nvgStroke(vg);

		std::shared_ptr<Font> font = panelFont();
		if (!font)
			return;
		nvgFontFaceId(vg, font->handle);

		const float left = mm2px(2.f);
		const float right = w - mm2px(2.f);
		const float top = mm2px(5.2f);
		const float bottom = h - mm2px(5.2f);
		const float gw = right - left;
		const float gh = bottom - top;

		// Grid.
		nvgStrokeColor(vg, nvgRGB(0x18, 0x2d, 0x30));
		nvgStrokeWidth(vg, 0.5f);
		for (int i = 1; i < 4; ++i) {
			float y = top + gh * (float) i / 4.f;
			nvgBeginPath(vg);
			nvgMoveTo(vg, left, y);
			nvgLineTo(vg, right, y);
			nvgStroke(vg);
			float x = left + gw * (float) i / 4.f;
			nvgBeginPath(vg);
			nvgMoveTo(vg, x, top);
			nvgLineTo(vg, x, bottom);
			nvgStroke(vg);
		}

		// Spectra: A above the centre line, B mirrored below it.
		const float mid = top + gh * 0.5f;
		auto drawSpectrum = [&](int side, NVGcolor color) {
			const float sign = side == 0 ? -1.f : 1.f;
			nvgBeginPath(vg);
			for (int b = 0; b < SPECTRAL_DISPLAY_BINS; ++b) {
				float amp = std::max(0.f, std::min(1.f, s.status.spectrum[side][b]));
				float v = std::pow(amp, 0.35f);
				float x = left + gw * ((float) b + 0.5f) / (float) SPECTRAL_DISPLAY_BINS;
				nvgMoveTo(vg, x, mid);
				nvgLineTo(vg, x, mid + sign * v * gh * 0.48f);
			}
			nvgStrokeColor(vg, color);
			nvgStrokeWidth(vg, std::max(1.f, gw / (float) SPECTRAL_DISPLAY_BINS * 0.55f));
			nvgStroke(vg);
		};
		drawSpectrum(0, kAmber);
		drawSpectrum(1, kCyan);

		// One status line per side: mode, array, options, Sub/CV.
		for (int side = 0; side < 2; ++side) {
			const float y = side == 0 ? mm2px(2.6f) : h - mm2px(2.6f);
			const NVGcolor color = side == 0 ? kAmber : kCyan;
			const int mode = s.status.mode[side] & 3;
			std::string line = string::f("%c %s", side == 0 ? 'A' : 'B', kModeNames[mode]);
			if (mode == SPECTRAL_ARRAY || mode == SPECTRAL_LIVE)
				line += string::f("  #%02d", s.status.arraySlot[side] + 1);
			if (mode == SPECTRAL_ARRAY && !s.status.arrayUser[side])
				line += " (default)";
			if (mode == SPECTRAL_ARRAY && s.status.fineScan[side])
				line += "  FINE";
			if (mode != SPECTRAL_LIVE && s.status.lowFreq[side])
				line += "  LF";
			nvgFontSize(vg, mm2px(1.45f));
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
			nvgFillColor(vg, color);
			nvgText(vg, mm2px(1.6f), y, line.c_str(), NULL);

			// Sub/CV meter.
			nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
			nvgFillColor(vg, kDim);
			const char* sub = kSubNames[std::max(0, std::min(SPECTRAL_NUM_SUB_MODES - 1, s.status.subMode[side]))];
			float barW = mm2px(7.f);
			float barH = mm2px(1.1f);
			float bx = w - mm2px(1.6f) - barW;
			nvgText(vg, bx - mm2px(1.f), y, sub, NULL);
			nvgBeginPath(vg);
			nvgRect(vg, bx, y - barH * 0.5f, barW, barH);
			nvgFillColor(vg, nvgRGB(0x12, 0x20, 0x24));
			nvgFill(vg);
			float v = std::max(0.f, std::min(1.f, s.status.subLevel[side]));
			nvgBeginPath(vg);
			nvgRect(vg, bx, y - barH * 0.5f, barW * v, barH);
			nvgFillColor(vg, s.status.subIsCv[side] ? nvgRGB(0x8f, 0xb8, 0xc8) : color);
			nvgFill(vg);
		}

		// Centre status: capture progress, slot selection, Follow.
		nvgFontSize(vg, mm2px(1.4f));
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
		std::string centre;
		NVGcolor centreColor = kDim;
		if (s.status.recording[0] || s.status.recording[1]) {
			int side = s.status.recording[0] ? 0 : 1;
			centre = string::f("CAPTURE %c %d/%d", side == 0 ? 'A' : 'B',
				(int) (s.status.recordProgress[side] * (float) SPECTRAL_MAX_SPECTRA), SPECTRAL_MAX_SPECTRA);
			centreColor = kRed;
		}
		else if (s.busy) {
			centre = "LOADING";
		}
		else if (s.status.followMode == SPECTRAL_FOLLOW_ON) {
			centre = "FOLLOW";
			centreColor = kGreen;
		}
		else if (s.status.followMode == SPECTRAL_FOLLOW_SYNC) {
			centre = "SYNC";
			centreColor = kAmber;
		}
		if (!centre.empty()) {
			nvgFillColor(vg, centreColor);
			nvgText(vg, right - mm2px(0.5f), mid - mm2px(1.6f), centre.c_str(), NULL);
		}
		if (s.slotDisplay) {
			nvgFontSize(vg, mm2px(3.2f));
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgFillColor(vg, kInk);
			nvgText(vg, w * 0.5f, mid, string::f("ARRAY %02d", s.slotDisplayValue + 1).c_str(), NULL);
		}
	}
};

// Lights when the two cores sit near a consonant interval: green for
// unison/octaves, fifths and fourths; red for thirds and sixths.
struct IntervalLed : Widget {
	Spectraweave* module = nullptr;

	int state() {
		if (!module)
			return 0;
		SpectraweaveSnapshot s;
		readSnapshot(module, s);
		return s.status.tuning;
	}

	void draw(const DrawArgs& args) override {
		float r = box.size.x * 0.5f;
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, r, r, r);
		nvgFillColor(args.vg, nvgRGB(0x18, 0x24, 0x26));
		nvgFill(args.vg);
		nvgStrokeColor(args.vg, nvgRGB(0x2c, 0x44, 0x46));
		nvgStrokeWidth(args.vg, 0.6f);
		nvgStroke(args.vg);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1)
			return;
		int t = state();
		if (t == 0)
			return;
		NVGcolor c = t == 1 ? kGreen : kRed;
		float r = box.size.x * 0.5f;
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, r, r, r * 0.85f);
		nvgFillColor(args.vg, c);
		nvgFill(args.vg);
		// Halo.
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, r, r, r * 2.4f);
		NVGcolor icol = c;
		icol.a = 0.25f;
		NVGcolor ocol = c;
		ocol.a = 0.f;
		nvgFillPaint(args.vg, nvgRadialGradient(args.vg, r, r, r * 0.8f, r * 2.4f, icol, ocol));
		nvgFill(args.vg);
	}
};

} // namespace

SpectraweaveWidget::SpectraweaveWidget(Spectraweave* module) {
	this->module = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Spectraweave.svg")));

	addChild(createWidgetCentered<ScrewSilver>(Vec(10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(10, box.size.y - 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, box.size.y - 10)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	SpectralDisplay* display = createWidget<SpectralDisplay>(P(8.f, 52.f));
	display->module = module;
	display->setSize(mm2px(Vec(72.f, 28.f)));
	addChild(display);

	for (int side = 0; side < 2; ++side) {
		const float oy = kSideY[side];
		const int po = side == 0 ? 0 : Spectraweave::FREQ_B_PARAM - Spectraweave::FREQ_A_PARAM;
		const int io = side == 0 ? 0 : Spectraweave::VOCT_B_INPUT - Spectraweave::VOCT_A_INPUT;
		const int oo = side == 0 ? 0 : Spectraweave::SINE_B_OUTPUT - Spectraweave::SINE_A_OUTPUT;

		addParam(createParamCentered<RoundBlackKnob>(P(kColX[0], oy + kKnobY), module, Spectraweave::FREQ_A_PARAM + po));
		addParam(createParamCentered<RoundBlackKnob>(P(kColX[1], oy + kKnobY), module, Spectraweave::SLIDE_A_PARAM + po));
		addParam(createParamCentered<RoundBlackKnob>(P(kColX[2], oy + kKnobY), module, Spectraweave::PARTIALS_A_PARAM + po));
		addParam(createParamCentered<RoundBlackKnob>(P(kColX[3], oy + kKnobY), module, Spectraweave::FOCUS_A_PARAM + po));
		addParam(createParamCentered<RoundBlackKnob>(P(kColX[4], oy + kKnobY), module, Spectraweave::IN_A_PARAM + po));

		addParam(createParamCentered<Trimpot>(P(kColX[0], oy + kTrimY), module, Spectraweave::FINE_A_PARAM + po));
		addParam(createParamCentered<Trimpot>(P(kColX[1], oy + kTrimY), module, Spectraweave::SLIDE_ATT_A_PARAM + po));
		addParam(createParamCentered<Trimpot>(P(kColX[2], oy + kTrimY), module, Spectraweave::PARTIALS_ATT_A_PARAM + po));
		addParam(createParamCentered<Trimpot>(P(kColX[3], oy + kTrimY), module, Spectraweave::FOCUS_ATT_A_PARAM + po));

		addInput(createInputCentered<PJ301MPort>(P(kColX[0], oy + kJackY), module, Spectraweave::VOCT_A_INPUT + io));
		addInput(createInputCentered<PJ301MPort>(P(kColX[1], oy + kJackY), module, Spectraweave::SLIDE_CV_A_INPUT + io));
		addInput(createInputCentered<PJ301MPort>(P(kColX[2], oy + kJackY), module, Spectraweave::PARTIALS_CV_A_INPUT + io));
		addInput(createInputCentered<PJ301MPort>(P(kColX[3], oy + kJackY), module, Spectraweave::FOCUS_CV_A_INPUT + io));
		addInput(createInputCentered<PJ301MPort>(P(kColX[4], oy + kJackY), module, Spectraweave::IN_A_INPUT + io));
		addInput(createInputCentered<PJ301MPort>(P(kClockX, oy + kKnobY), module, Spectraweave::CLOCK_A_INPUT + io));

		const int modeParam = side == 0 ? Spectraweave::MODE_A_PARAM : Spectraweave::MODE_B_PARAM;
		const int shiftParam = side == 0 ? Spectraweave::SHIFT_A_PARAM : Spectraweave::SHIFT_B_PARAM;
		const int modeLight = side == 0 ? Spectraweave::MODE_A_LIGHT : Spectraweave::MODE_B_LIGHT;
		const int shiftLight = side == 0 ? Spectraweave::SHIFT_A_LIGHT : Spectraweave::SHIFT_B_LIGHT;
		addParam(createParamCentered<VCVButton>(P(kModeX, oy + kKnobY), module, modeParam));
		addChild(createLightCentered<MediumLight<GreenLight>>(P(kModeX + kLightDX, oy + kKnobY), module, modeLight));
		addParam(createParamCentered<VCVButton>(P(kShiftX, oy + kKnobY), module, shiftParam));
		addChild(createLightCentered<MediumLight<YellowLight>>(P(kShiftX + kLightDX, oy + kKnobY), module, shiftLight));

		addOutput(createOutputCentered<PJ301MPort>(P(kOutX[0], oy + kJackY), module, Spectraweave::SINE_A_OUTPUT + oo));
		addOutput(createOutputCentered<PJ301MPort>(P(kOutX[1], oy + kJackY), module, Spectraweave::SUB_A_OUTPUT + oo));
		addOutput(createOutputCentered<PJ301MPort>(P(kOutX[2], oy + kJackY), module, Spectraweave::ODD_A_OUTPUT + oo));
		addOutput(createOutputCentered<PJ301MPort>(P(kOutX[3], oy + kJackY), module, Spectraweave::EVEN_A_OUTPUT + oo));
	}

	// Shared FM / Follow band.
	addParam(createParamCentered<RoundBlackKnob>(P(kFmKnobX, kFmY[0]), module, Spectraweave::FM_A_PARAM));
	addParam(createParamCentered<Trimpot>(P(kFmTrimX, kFmY[0]), module, Spectraweave::FM_A_ATT_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(kFmJackX, kFmY[0]), module, Spectraweave::FM_A_CV_INPUT));
	addParam(createParamCentered<RoundBlackKnob>(P(kFmKnobX, kFmY[1]), module, Spectraweave::FM_B_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(kFmJackX, kFmY[1]), module, Spectraweave::FM_B_CV_INPUT));
	addParam(createParamCentered<VCVButton>(P(kFollowX, kFmY[0]), module, Spectraweave::FOLLOW_PARAM));
	addChild(createLightCentered<MediumLight<GreenLight>>(P(kFollowX + kLightDX, kFmY[0]), module, Spectraweave::FOLLOW_LIGHT));

	addParam(createParamCentered<RoundBlackKnob>(P(kWildX, kFmY[1]), module, Spectraweave::WILD_PARAM));
	addInput(createInputCentered<PJ301MPort>(P(kWildCvX, kFmY[1]), module, Spectraweave::WILD_CV_INPUT));

	IntervalLed* interval = createWidgetCentered<IntervalLed>(P(kIntervalX, kFmY[0]));
	interval->box.size = mm2px(Vec(3.f, 3.f));
	interval->box.pos = P(kIntervalX, kFmY[0]).minus(interval->box.size.div(2.f));
	interval->module = module;
	addChild(interval);
}

void SpectraweaveWidget::step() {
	ModuleWidget::step();
	Spectraweave* m = dynamic_cast<Spectraweave*>(this->module);
	if (!m)
		return;
	// Keep the patch's copy of the arrays current (about once a second).
	if (++dirtyCounter >= 60) {
		dirtyCounter = 0;
		m->checkDirty();
	}
}

void SpectraweaveWidget::appendContextMenu(Menu* menu) {
	Spectraweave* m = dynamic_cast<Spectraweave*>(this->module);
	if (!m)
		return;
	typedef SpectraCommand C;
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Spectraweave"));

	for (int side = 0; side < 2; ++side) {
		std::string name = side == 0 ? "Side A" : "Side B";
		menu->addChild(createSubmenuItem(name, "", [=](Menu* sub) {
			sub->addChild(createIndexSubmenuItem("Mode", {"Live", "Array", "Noise", "Chaos"},
				[=]() { return (size_t) m->engine.mode[side]; },
				[=](size_t i) { m->sendCommand(C::SET_MODE, side, (int) i); }));
			std::vector<std::string> slots;
			for (int i = 0; i < SPECTRAL_SLOTS; ++i)
				slots.push_back(string::f("Array %02d", i + 1));
			sub->addChild(createIndexSubmenuItem("Array slot", slots,
				[=]() { return (size_t) m->engine.arraySlot[side]; },
				[=](size_t i) { m->sendCommand(C::SET_SLOT, side, (int) i); }));
			bool live = m->engine.mode[side] == SPECTRAL_LIVE;
			sub->addChild(createMenuItem(m->engine.isRecording(side) ? "Stop capture" : "Capture into the selected array",
				"Shift+Mode", [=]() { m->sendCommand(C::RECORD_TOGGLE, side); }, !live));
			sub->addChild(createMenuItem("Clear the selected array", "hold both Shifts",
				[=]() { m->sendCommand(C::DELETE_SLOT, side, m->engine.arraySlot[side]); }));
			sub->addChild(new MenuSeparator);
			sub->addChild(createBoolMenuItem("Low frequency", "Shift+Mode",
				[=]() { return m->engine.lowFreq[side]; },
				[=](bool v) { m->sendCommand(C::SET_LOW_FREQ, side, v ? 1 : 0); }));
			sub->addChild(createIndexSubmenuItem("Array Focus", {"Spectral contrast", "Fine position"},
				[=]() { return (size_t) (m->engine.fineScan[side] ? 1 : 0); },
				[=](size_t i) { m->sendCommand(C::SET_FINE_SCAN, side, (int) i); }));
			sub->addChild(createIndexSubmenuItem("Sub/CV output",
				{"Auto", "Sub oscillator", "Stepped random", "Smooth random", "Triangle LFO", "Ramp LFO"},
				[=]() { return (size_t) m->engine.subMode[side]; },
				[=](size_t i) { m->sendCommand(C::SET_SUB, side, (int) i); }));
			sub->addChild(createIndexSubmenuItem("Auto in Live mode", {"Envelope follower", "Sub oscillator"},
				[=]() { return (size_t) (m->engine.liveSub[side] ? 1 : 0); },
				[=](size_t i) { m->sendCommand(C::SET_LIVE_SUB, side, (int) i); }));
		}));
	}

	menu->addChild(createIndexSubmenuItem("Follow", {"Off", "Follow", "Sync"},
		[=]() { return (size_t) m->engine.followMode; },
		[=](size_t i) { m->sendCommand(C::SET_FOLLOW, 0, (int) i); }));
	menu->addChild(createMenuItem("Reseed random CV", "", [=]() { m->sendCommand(C::RESEED, 0, 0, random::u32() | 1u); }));

	menu->addChild(createSubmenuItem("Arrays", "", [=](Menu* sub) {
		sub->addChild(createMenuLabel("Arrays are saved with the patch."));
		sub->addChild(createMenuItem("Copy captured arrays to the library", "", [=]() {
			Spectraweave::Job job;
			job.type = Spectraweave::Job::SAVE_DIR;
			job.dir = Spectraweave::libraryDir();
			job.markSaved = false;
			m->postJob(job);
		}));
		sub->addChild(createMenuItem("Load arrays from the library", "", [=]() {
			Spectraweave::Job job;
			job.type = Spectraweave::Job::LOAD_DIR;
			job.dir = Spectraweave::libraryDir();
			job.markSaved = false;
			m->postJob(job);
		}));
		sub->addChild(createMenuItem("Open the library folder", "", [=]() {
			std::string dir = Spectraweave::libraryDir();
			system::createDirectories(dir);
			system::openDirectory(dir);
		}));
		sub->addChild(createMenuItem("Clear all arrays in this module", "", [=]() {
			for (int s = 0; s < 2; ++s)
				for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot)
					m->sendCommand(C::DELETE_SLOT, s, slot);
		}));
		sub->addChild(createMenuLabel(Spectraweave::libraryDir()));
	}));

	menu->addChild(createSubmenuItem("Panel gestures", "", [=](Menu* sub) {
		sub->addChild(createMenuLabel("Mode: next mode"));
		sub->addChild(createMenuLabel("Shift: manual clock (tap tempo in the CV modes)"));
		sub->addChild(createMenuLabel("Shift + Mode: capture (Live) / low frequency"));
		sub->addChild(createMenuLabel("Shift + Follow: next Sub/CV output"));
		sub->addChild(createMenuLabel("Hold Shift 2 s (Array): Focus as fine position"));
		sub->addChild(createMenuLabel("Hold one Shift, tap the other: next array"));
		sub->addChild(createMenuLabel("Hold both Shifts 2 s: clear the array"));
		sub->addChild(createMenuLabel("Follow: off / follow / sync"));
	}));
}

} // namespace tapefield
