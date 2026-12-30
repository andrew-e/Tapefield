#include "ReelweaveWidget.hpp"

#include <cmath>
#include <cstdlib>

#include <osdialog.h>

#include "../Reelweave.hpp"
#include "../plugin.hpp"

namespace tapefield {
namespace {

Vec P(float x, float y) {
	return mm2px(Vec(x, y));
}

// Panel layout (mm). In, S.O.S. (the input/loop mix) and Out across the top, then
// the tape. Gene/Slide/Organize on the left, the transport in the middle, and
// Morph/Wild and the control outputs on the right.
namespace L {
const float TOP = 22.5f;
const Vec IN_L(9, TOP), IN_R(20.5f, TOP), SOS(56, TOP), SOS_CV(67.5f, TOP), OUT_L(101.5f, TOP), OUT_R(113, TOP);
const Vec GENE(17, 66), SLIDE(17, 88.5f), ORGANIZE(17, 111);
const Vec GENE_ATT(32, 61), GENE_CV(32, 70.7f), SLIDE_ATT(32, 83.5f), SLIDE_CV(32, 93.2f), ORGANIZE_ATT(32, 106), ORGANIZE_CV(32, 115.7f);
const Vec VARI(61, 67), VARI_ATT(53, 83.2f), VARI_CV(69, 83.2f);
const Vec REC(48, 96.2f), SPLICE(61, 96.2f), SHIFT(74, 96.2f);
const Vec REC_IN(48, 104.6f), SPLICE_IN(61, 104.6f), SHIFT_IN(74, 104.6f);
const Vec CLOCK(53, 117), PLAY(69, 117);
const Vec MORPH(105, 66), MORPH_CV(90, 66), WILD(105, 88.5f), WILD_CV(90, 88.5f);
const Vec CV_OUT(91, 112), EOSG(105, 112);
} // namespace L

struct PanelLabels : Widget {
	void label(NVGcontext* vg, float x, float y, const char* t) {
		nvgText(vg, mm2px(x), mm2px(y), t, NULL);
	}

	void draw(const DrawArgs& args) override {
		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		NVGcontext* vg = args.vg;
		nvgFontFaceId(vg, font->handle);

		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
		nvgFontSize(vg, mm2px(5.2f));
		nvgFillColor(vg, nvgRGB(0xf0, 0xd6, 0xae));
		label(vg, 7.f, 8.6f, "REELWEAVE");
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
		nvgFontSize(vg, mm2px(2.3f));
		nvgFillColor(vg, nvgRGB(0xd8, 0xa5, 0x72));
		label(vg, 115.f, 8.6f, "TAPE MICROSOUND PROCESSOR");

		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, nvgRGB(0xd8, 0xa5, 0x72));
		nvgFontSize(vg, mm2px(2.5f));
		label(vg, L::GENE.x, L::GENE.y - 10.4f, "GENE");
		label(vg, L::SLIDE.x, L::SLIDE.y - 10.4f, "SLIDE");
		label(vg, L::ORGANIZE.x, L::ORGANIZE.y - 10.4f, "ORGANIZE");
		label(vg, L::VARI.x, L::VARI.y - 11.4f, "VARI-SPEED");
		label(vg, L::MORPH.x, L::MORPH.y - 10.4f, "MORPH");
		label(vg, L::WILD.x, L::WILD.y - 10.4f, "WILD");
		nvgFontSize(vg, mm2px(2.1f));
		label(vg, L::REC.x, L::REC.y - 4.4f, "REC");
		label(vg, L::SPLICE.x, L::SPLICE.y - 4.4f, "SPLICE");
		label(vg, L::SHIFT.x, L::SHIFT.y - 4.4f, "SHIFT");

		nvgFillColor(vg, nvgRGB(0x8f, 0xa8, 0xa8));
		nvgFontSize(vg, mm2px(1.7f));
		label(vg, L::GENE_CV.x, L::GENE_CV.y + 4.8f, "CV");
		label(vg, L::SLIDE_CV.x, L::SLIDE_CV.y + 4.8f, "CV");
		label(vg, L::ORGANIZE_CV.x, L::ORGANIZE_CV.y + 4.8f, "CV");
		for (const Vec& att : {L::GENE_ATT, L::SLIDE_ATT, L::ORGANIZE_ATT})
			label(vg, att.x, att.y - 4.2f, "AMT");
		label(vg, L::VARI_CV.x + 5.8f, L::VARI_CV.y, "CV");
		label(vg, L::VARI_ATT.x - 5.6f, L::VARI_ATT.y, "AMT");
		label(vg, L::MORPH_CV.x, L::MORPH_CV.y + 5.f, "CV");
		label(vg, L::SOS_CV.x, L::TOP - 6.2f, "CV");
		label(vg, L::WILD_CV.x, L::WILD_CV.y + 5.f, "CV");
		label(vg, L::CLOCK.x, L::CLOCK.y - 5.6f, "CLOCK");
		label(vg, L::PLAY.x, L::PLAY.y - 5.6f, "PLAY");

		nvgFillColor(vg, nvgRGB(0xb8, 0xc9, 0xc9));
		nvgFontSize(vg, mm2px(1.8f));
		label(vg, L::IN_L.x, L::TOP - 6.2f, "IN L");
		label(vg, L::IN_R.x, L::TOP - 6.2f, "IN R");
		label(vg, L::SOS.x, L::TOP - 6.2f, "S.O.S.");
		label(vg, L::OUT_L.x, L::TOP - 6.2f, "OUT L");
		label(vg, L::OUT_R.x, L::TOP - 6.2f, "OUT R");
		label(vg, L::CV_OUT.x, L::CV_OUT.y - 5.8f, "CV OUT");
		label(vg, L::EOSG.x, L::EOSG.y - 5.8f, "EOSG");
	}
};

} // namespace

struct TapeDisplay : Widget {
	Reelweave* module = nullptr;

	void draw(const DrawArgs& args) override {
		UiSnapshot s;
		if (module) {
			readSnapshot(module, s);
		}

		NVGcontext* vg = args.vg;
		float w = box.size.x;
		float h = box.size.y;
		double t = system::getTime();

		nvgBeginPath(vg);
		nvgRoundedRect(vg, 1.f, 1.f, w - 2.f, h - 2.f, mm2px(2.f));
		nvgFillColor(vg, nvgRGB(0x03, 0x0d, 0x0e));
		nvgFill(vg);
		bool fullFlash = s.reelFull && std::fmod(t, 0.25) < 0.125;
		nvgStrokeColor(vg, fullFlash ? nvgRGB(0xff, 0xff, 0xff) : (s.recording ? nvgRGB(0xe8, 0x5f, 0x4a) : nvgRGB(0x4b, 0x7a, 0x7b)));
		nvgStrokeWidth(vg, s.recording ? 2.2f : 1.2f);
		nvgStroke(vg);

		float margin = mm2px(3.f);
		float top = mm2px(2.6f);
		float railY = h * 0.53f;
		float railL = margin + mm2px(9.f);
		float railR = w - margin - mm2px(9.f);

		// Tape reels.
		float reelR = mm2px(4.8f);
		float reelY = railY;
		for (float x : {margin + reelR, w - margin - reelR}) {
			nvgBeginPath(vg);
			nvgCircle(vg, x, reelY, reelR);
			nvgStrokeColor(vg, nvgRGB(0x3f, 0x67, 0x68));
			nvgStrokeWidth(vg, 1.4f);
			nvgStroke(vg);
			nvgBeginPath(vg);
			nvgCircle(vg, x, reelY, reelR * 0.28f);
			nvgFillColor(vg, nvgRGB(0xb8, 0x79, 0x45));
			nvgFill(vg);
			for (int i = 0; i < 4; i++) {
				float a = i * (float) M_PI * 0.5f + s.playhead * 8.f;
				nvgBeginPath(vg);
				nvgMoveTo(vg, x + std::cos(a) * reelR * 0.35f, reelY + std::sin(a) * reelR * 0.35f);
				nvgLineTo(vg, x + std::cos(a) * reelR * 0.82f, reelY + std::sin(a) * reelR * 0.82f);
				nvgStrokeColor(vg, nvgRGB(0x4b, 0x7a, 0x7b));
				nvgStrokeWidth(vg, 1.f);
				nvgStroke(vg);
			}
		}

		// Tape rail and splice markers.
		nvgBeginPath(vg);
		nvgMoveTo(vg, railL, railY);
		nvgLineTo(vg, railR, railY);
		nvgStrokeColor(vg, nvgRGB(0x2a, 0x4c, 0x4e));
		nvgStrokeWidth(vg, 3.f);
		nvgStroke(vg);

		int count = std::max(1, s.spliceCount);
		int current = std::max(0, std::min(count - 1, s.splice));
		int slots = std::max(1, s.reelBankCount + 1);
		int selected = std::max(0, std::min(slots - 1, s.reelSelect));
		int divisions = s.reelMode ? slots : count;
		int highlight = s.reelMode ? selected : current;
		bool newSlotPulse = s.reelMode && selected >= s.reelBankCount;

		for (int i = 1; i < divisions; i++) {
			float x = railL + (railR - railL) * ((float) i / divisions);
			nvgBeginPath(vg);
			nvgMoveTo(vg, x, railY - mm2px(2.2f));
			nvgLineTo(vg, x, railY + mm2px(2.2f));
			nvgStrokeColor(vg, s.reelMode ? nvgRGB(0x4b, 0x7a, 0x7b) : nvgRGB(0xb8, 0x79, 0x45));
			nvgStrokeWidth(vg, 1.f);
			nvgStroke(vg);
		}
		float currentStart = railL + (railR - railL) * ((float) highlight / divisions);
		float currentEnd = railL + (railR - railL) * ((float) (highlight + 1) / divisions);
		nvgBeginPath(vg);
		nvgRect(vg, currentStart, railY - mm2px(1.2f), currentEnd - currentStart, mm2px(2.4f));
		NVGcolor hl = s.reelMode ? nvgRGB(0x7d, 0x5a, 0x38) : nvgRGB(0x2d, 0x76, 0x7a);
		if (newSlotPulse)
			hl = nvgRGBf(0.55f + 0.45f * (float) std::fabs(std::sin(t * 4.0)), 0.6f, 0.7f);
		nvgFillColor(vg, hl);
		nvgFill(vg);

		if (!s.reelMode) {
			float geneX = currentStart + (currentEnd - currentStart) * s.geneStart;
			float geneW = std::max(1.f, (currentEnd - currentStart) * s.geneLength);
			nvgBeginPath(vg);
			nvgRect(vg, geneX, railY - mm2px(3.2f), geneW, mm2px(6.4f));
			nvgFillColor(vg, nvgRGBA(0xd8, 0xa5, 0x72, 58));
			nvgFill(vg);

			float playX = currentStart + (currentEnd - currentStart) * s.playhead;
			nvgBeginPath(vg);
			nvgMoveTo(vg, playX, railY - mm2px(5.f));
			nvgLineTo(vg, playX, railY + mm2px(5.f));
			nvgStrokeColor(vg, s.recording ? nvgRGB(0xff, 0x6b, 0x52) : nvgRGB(0xec, 0xdc, 0xba));
			nvgStrokeWidth(vg, 1.8f);
			nvgStroke(vg);
		}

		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		nvgFontFaceId(vg, font->handle);
		nvgFontSize(vg, mm2px(2.6f));
		nvgFillColor(vg, nvgRGB(0xb8, 0xc9, 0xc9));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
		std::string line1;
		if (s.reelMode) {
			if (s.reelSelect >= s.reelBankCount)
				line1 = string::f("REEL MODE  NEW REEL  %d/%d", s.reelSelect + 1, slots);
			else
				line1 = string::f("REEL MODE  REEL %02d/%02d", s.reelSelect + 1, std::max(1, s.reelBankCount));
		}
		else {
			int reel = s.activeReelSlot >= 0 ? s.activeReelSlot + 1 : 1;
			line1 = string::f("%s %02d  SPLICE %02d/%02d", s.folderMode ? "CARD" : "REEL", reel, current + 1, count);
		}
		nvgText(vg, margin, top, line1.c_str(), NULL);

		// Speed chip: stop / unity / octave colours (original palette).
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
		std::string speed;
		float as = std::fabs(s.speed);
		NVGcolor speedColor = nvgRGB(0xb8, 0xc9, 0xc9);
		if (s.timeStretch)
			speed = string::f("STRETCH %.2fx", s.stretchFactor);
		else if (as < 0.001f) {
			speed = "STOP";
			speedColor = nvgRGB(0xe8, 0x6a, 0x52);
		}
		else {
			speed = string::f("%.2fx %s", as, s.speed < 0.f ? "REV" : "FWD");
			if (std::fabs(as - 1.f) < 0.01f)
				speedColor = nvgRGB(0x7a, 0xd8, 0x8a);
			else if (std::fabs(as - 2.f) < 0.02f)
				speedColor = nvgRGB(0x8a, 0xc8, 0xe8);
			else if (std::fabs(as - 0.5f) < 0.01f)
				speedColor = nvgRGB(0xe8, 0xb8, 0x9a);
		}
		nvgFillColor(vg, speedColor);
		nvgText(vg, w - margin, top, speed.c_str(), NULL);

		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM);
		nvgFillColor(vg, s.recording ? nvgRGB(0xff, 0x8b, 0x6e) : nvgRGB(0x5f, 0x86, 0x87));
		const char* mode = s.reelFull ? "REEL FULL" : (s.reelMode ? "REEL MODE" : (s.recording ? "RECORD" : (s.armed ? "ARMED" : (s.playing ? "PLAY" : "STOPPED"))));
		nvgText(vg, margin, h - mm2px(1.6f), mode, NULL);

		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BOTTOM);
		nvgFillColor(vg, nvgRGB(0x5f, 0x86, 0x87));
		std::string right;
		if (s.morphDensity < 0.99f)
			right = "GAP";
		else if (s.morphDensity < 1.01f)
			right = "SEAMLESS";
		else
			right = string::f("x%.1f", s.morphDensity);
		right += string::f("  %d GENE%s", s.activeVoices, s.activeVoices == 1 ? "" : "S");
		if (s.clockConnected)
			right += "  CLK";
		if (s.deleteLocked)
			right += "  DEL LOCK";
		if (s.busy)
			right += "  BUSY";
		nvgText(vg, w - margin, h - mm2px(1.6f), right.c_str(), NULL);
	}
};

ReelweaveWidget::ReelweaveWidget(Reelweave* module) {
	reelweave = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Reelweave.svg")));

	addChild(createWidgetCentered<ScrewSilver>(Vec(10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(10, box.size.y - 10)));
	addChild(createWidgetCentered<ScrewSilver>(Vec(box.size.x - 10, box.size.y - 10)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	display = createWidget<TapeDisplay>(P(6.f, 30.f));
	display->module = module;
	display->setSize(mm2px(Vec(110.f, 21.f)));
	addChild(display);

	auto at = [](Vec v) { return mm2px(v); };
	addParam(createParamCentered<Davies1900hLargeBlackKnob>(at(L::GENE), module, Reelweave::GENE_PARAM));
	addParam(createParamCentered<Davies1900hLargeBlackKnob>(at(L::SLIDE), module, Reelweave::SLIDE_PARAM));
	addParam(createParamCentered<Davies1900hLargeBlackKnob>(at(L::ORGANIZE), module, Reelweave::ORGANIZE_PARAM));
	addParam(createParamCentered<RoundHugeBlackKnob>(at(L::VARI), module, Reelweave::VARI_PARAM));
	addParam(createParamCentered<Davies1900hLargeBlackKnob>(at(L::MORPH), module, Reelweave::MORPH_PARAM));
	addParam(createParamCentered<RoundBlackKnob>(at(L::SOS), module, Reelweave::SOS_PARAM));
	addParam(createParamCentered<Davies1900hLargeBlackKnob>(at(L::WILD), module, Reelweave::WILD_PARAM));
	addParam(createParamCentered<Trimpot>(at(L::GENE_ATT), module, Reelweave::GENE_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(at(L::SLIDE_ATT), module, Reelweave::SLIDE_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(at(L::ORGANIZE_ATT), module, Reelweave::ORGANIZE_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(at(L::VARI_ATT), module, Reelweave::VARI_ATT_PARAM));

	addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<RedLight>>>(at(L::REC), module, Reelweave::REC_BUTTON_PARAM, Reelweave::REC_LIGHT));
	addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<YellowLight>>>(at(L::SPLICE), module, Reelweave::SPLICE_BUTTON_PARAM, Reelweave::SPLICE_LIGHT));
	addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<GreenLight>>>(at(L::SHIFT), module, Reelweave::SHIFT_BUTTON_PARAM, Reelweave::SHIFT_LIGHT));

	addInput(createInputCentered<PJ301MPort>(at(L::GENE_CV), module, Reelweave::GENE_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::SLIDE_CV), module, Reelweave::SLIDE_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::ORGANIZE_CV), module, Reelweave::ORGANIZE_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::VARI_CV), module, Reelweave::VARI_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::MORPH_CV), module, Reelweave::MORPH_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::SOS_CV), module, Reelweave::SOS_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::WILD_CV), module, Reelweave::WILD_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::CLOCK), module, Reelweave::CLOCK_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::PLAY), module, Reelweave::PLAY_INPUT));

	addInput(createInputCentered<PJ301MPort>(at(L::IN_L), module, Reelweave::AUDIO_L_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::IN_R), module, Reelweave::AUDIO_R_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::REC_IN), module, Reelweave::REC_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::SPLICE_IN), module, Reelweave::SPLICE_INPUT));
	addInput(createInputCentered<PJ301MPort>(at(L::SHIFT_IN), module, Reelweave::SHIFT_INPUT));
	addOutput(createOutputCentered<PJ301MPort>(at(L::CV_OUT), module, Reelweave::CV_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(at(L::EOSG), module, Reelweave::EOSG_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(at(L::OUT_L), module, Reelweave::AUDIO_L_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(at(L::OUT_R), module, Reelweave::AUDIO_R_OUTPUT));
}

void ReelweaveWidget::appendContextMenu(Menu* menu) {
	Reelweave* m = reelweave;
	if (!m)
		return;
	auto optionsChanged = [m]() { m->writeOptionsFile(); };

	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Reel"));
	menu->addChild(createMenuItem("Load reel (WAV)...", "", [=]() {
		char* path = osdialog_file(OSDIALOG_OPEN, NULL, NULL, NULL);
		if (!path)
			return;
		m->requestLoad(path);
		std::free(path);
	}));
	menu->addChild(createMenuItem("Save reel as WAV...", "", [=]() {
		char* path = osdialog_file(OSDIALOG_SAVE, NULL, "reel.wav", NULL);
		if (!path)
			return;
		std::string out = path;
		std::free(path);
		if (out.size() < 4 || out.substr(out.size() - 4) != ".wav")
			out += ".wav";
		m->requestExport(out);
	}));
	menu->addChild(createMenuItem("Clear reel", "", [=]() {
		if (osdialog_message(OSDIALOG_INFO, OSDIALOG_OK_CANCEL, "Clear the current reel and all splices?") == 1)
			m->requestClear();
	}));
	menu->addChild(createBoolPtrMenuItem("Embed reel in patch", "", &m->embedAudio));

	menu->addChild(createSubmenuItem("Reel folder (card-compatible)", "", [=](Menu* sub) {
		std::string folder;
		{
			std::lock_guard<std::mutex> lock(m->configMutex);
			folder = m->folderPath;
		}
		sub->addChild(createMenuLabel(folder.empty() ? "No folder" : folder));
		sub->addChild(createMenuItem("Use reel folder...", "", [=]() {
			char* path = osdialog_file(OSDIALOG_OPEN_DIR, NULL, NULL, NULL);
			if (!path)
				return;
			m->requestFolder(path);
			std::free(path);
		}));
		if (!folder.empty()) {
			sub->addChild(createMenuItem("Stop using folder", "", [=]() {
				std::lock_guard<std::mutex> lock(m->configMutex);
				m->folderPath.clear();
			}));
			sub->addChild(createMenuItem("Write options.txt", "", [=]() { m->writeOptionsFile(); }));
		}
		sub->addChild(createMenuLabel("Reels are mg1.wav ... mg9.wav, mga.wav ... mgw.wav"));
		sub->addChild(createMenuLabel("48 kHz 32-bit float stereo, splices as cue points"));
	}));

	menu->addChild(createSubmenuItem("Reel bank", "", [=](Menu* sub) {
		std::vector<std::string> paths;
		int active;
		{
			std::lock_guard<std::mutex> lock(m->configMutex);
			paths = m->reelPaths;
			active = m->activeReelSlot;
		}
		for (int i = 0; i < (int) paths.size(); i++) {
			std::string label = string::f("%02d  %s", i + 1, paths[i].empty() ? "New reel" : system::getFilename(paths[i]).c_str());
			sub->addChild(createCheckMenuItem(label, "", [=]() { return active == i; }, [=]() { m->requestSlot(i); }));
		}
		sub->addChild(new MenuSeparator);
		sub->addChild(createMenuItem("New reel slot", "", [=]() { m->requestSlot((int) paths.size()); }));
		sub->addChild(createMenuItem("Delete current slot", "", [=]() {
			Reelweave::Job j;
			j.type = Reelweave::Job::DELETE_SLOT;
			j.slot = active;
			m->postJob(j);
		}));
	}));

	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Input"));
	menu->addChild(createIndexPtrSubmenuItem("Input gain",
		{"Low (-3 dB)", "Modular (0 dB)", "Medium (+6 dB)", "High (+12 dB)"},
		&m->inputGainStep));
	menu->addChild(createIndexSubmenuItem("Seam crossfade", {"1 ms", "2 ms", "4 ms", "8 ms", "16 ms"},
		[=]() {
			const int v[] = {1, 2, 4, 8, 16};
			for (int i = 0; i < 5; ++i)
				if (m->seamMs <= v[i])
					return i;
			return 4;
		},
		[=](size_t i) {
			const int v[] = {1, 2, 4, 8, 16};
			m->seamMs = v[i];
		}));

	menu->addChild(createSubmenuItem("Options", "", [=](Menu* sub) {
		TapeOptions* o = &m->options;
		auto opt = [&](const char* name, std::vector<std::string> labels, int* field) {
			sub->addChild(createIndexSubmenuItem(name, labels,
				[=]() { return *field; },
				[=](size_t i) {
					*field = (int) i;
					optionsChanged();
				}));
		};
		opt("Vari-Speed response (vsop)", {"Classic bidirectional", "Bidirectional, 1 V/oct CV", "Forward only, 1 V/oct CV"}, &o->vsop);
		opt("Record source (inop)", {"Sound-on-sound mix", "Input only"}, &o->inop);
		opt("Right input (pmin)", {"Audio", "Play-position modulation (left unpatched)"}, &o->pmin);
		opt("Organize timing (omod)", {"End of gene", "Immediate"}, &o->omod);
		opt("Gene window (gnsm)", {"Classic", "Smooth"}, &o->gnsm);
		opt("Record buttons (rsop)", {"REC = current splice", "REC = new splice (swapped)"}, &o->rsop);
		opt("Play input (pmod)", {"Classic (gate)", "Momentary", "Trigger loop"}, &o->pmod);
		opt("Clock function (ckop)", {"Morph decides", "Gene shift only", "Time stretch only"}, &o->ckop);
		opt("CV out (cvop)", {"Envelope", "Gene ramp"}, &o->cvop);
		sub->addChild(createSubmenuItem("Chord ratios (mcr1-3)", string::f("%g/%g/%g", o->mcr[0], o->mcr[1], o->mcr[2]), [=](Menu* sub2) {
			struct Preset {
				const char* name;
				float r[3];
			};
			static const Preset presets[] = {
				{"Octave, fifth, two octaves (2/3/4)", {2.f, 3.f, 4.f}},
				{"Octaves (2/2/2)", {2.f, 2.f, 2.f}},
				{"Fifths (1.5/2/3)", {1.5f, 2.f, 3.f}},
				{"Down and up (0.5/2/4)", {0.5f, 2.f, 4.f}},
				{"Reversed copies (-1/2/-2)", {-1.f, 2.f, -2.f}},
				{"Unison (1/1/1)", {1.f, 1.f, 1.f}},
			};
			for (const Preset& p : presets) {
				bool on = o->mcr[0] == p.r[0] && o->mcr[1] == p.r[1] && o->mcr[2] == p.r[2];
				sub2->addChild(createCheckMenuItem(p.name, "", [=]() { return on; }, [=]() {
					for (int i = 0; i < 3; ++i)
						o->mcr[i] = p.r[i];
					optionsChanged();
				}));
			}
		}));
		sub->addChild(createBoolPtrMenuItem("After a split, keep playing the left part", "", &o->splitStaysLeft));
	}));
}

} // namespace tapefield
