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

struct PanelLabels : Widget {
	void draw(const DrawArgs& args) override {
		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		nvgFontFaceId(args.vg, font->handle);
		nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
		nvgFillColor(args.vg, nvgRGB(0xd8, 0xa5, 0x72));

		nvgFontSize(args.vg, mm2px(5.4f));
		nvgText(args.vg, mm2px(8.f), mm2px(16.2f), "TAPE MICROSOUND PROCESSOR", NULL);

		nvgFontSize(args.vg, mm2px(8.5f));
		nvgFillColor(args.vg, nvgRGB(0xf0, 0xd6, 0xae));
		nvgText(args.vg, mm2px(8.f), mm2px(11.2f), "REELWEAVE", NULL);

		nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgFillColor(args.vg, nvgRGB(0xb8, 0xc9, 0xc9));
		nvgFontSize(args.vg, mm2px(2.6f));

		const char* topLabels[] = {"GENE-SIZE", "SOS", "VARI-SPEED", "MORPH"};
		float topX[] = {18.f, 43.f, 68.f, 96.f};
		for (int i = 0; i < 4; i++)
			nvgText(args.vg, mm2px(topX[i]), mm2px(49.0f), topLabels[i], NULL);

		nvgText(args.vg, mm2px(18.f), mm2px(77.2f), "SLIDE", NULL);
		nvgText(args.vg, mm2px(96.f), mm2px(77.2f), "ORGANIZE", NULL);

		nvgFillColor(args.vg, nvgRGB(0x8f, 0xa8, 0xa8));
		nvgFontSize(args.vg, mm2px(1.8f));
		nvgText(args.vg, mm2px(31.f), mm2px(66.4f), "GENE CV", NULL);
		nvgText(args.vg, mm2px(68.f), mm2px(79.4f), "VARI CV", NULL);
		nvgText(args.vg, mm2px(31.f), mm2px(92.4f), "SLIDE CV", NULL);

		nvgFillColor(args.vg, nvgRGB(0xd8, 0xa5, 0x72));
		nvgFontSize(args.vg, mm2px(2.6f));
		nvgText(args.vg, mm2px(42.f), mm2px(103.2f), "REC", NULL);
		nvgText(args.vg, mm2px(58.f), mm2px(103.2f), "SPLICE", NULL);
		nvgText(args.vg, mm2px(74.f), mm2px(103.2f), "SHIFT", NULL);

		nvgFillColor(args.vg, nvgRGB(0x8f, 0xa8, 0xa8));
		nvgFontSize(args.vg, mm2px(2.15f));
		nvgText(args.vg, mm2px(9.f), mm2px(39.2f), "IN L", NULL);
		nvgText(args.vg, mm2px(19.f), mm2px(39.2f), "IN R", NULL);
		nvgText(args.vg, mm2px(103.f), mm2px(39.2f), "OUT L", NULL);
		nvgText(args.vg, mm2px(113.f), mm2px(39.2f), "OUT R", NULL);

		const char* row1[] = {"SOS", "GENE", "VARI", "MORPH", "SLIDE", "ORG", "CLK", "PLAY"};
		float row1X[] = {12, 26, 40, 54, 68, 82, 96, 110};
		for (int i = 0; i < 8; i++)
			nvgText(args.vg, mm2px(row1X[i]), mm2px(107.6f), row1[i], NULL);

		const char* row2[] = {"REC", "SPL", "SHIFT", "CV", "EOSG"};
		float row2X[] = {12, 26, 40, 54, 68};
		for (int i = 0; i < 5; i++)
			nvgText(args.vg, mm2px(row2X[i]), mm2px(118.0f), row2[i], NULL);
	}
};

} // namespace

struct TapeDisplay : Widget {
	Reelweave* module = nullptr;

	void draw(const DrawArgs& args) override {
		UiSnapshot s;
		if (module) {
			int idx = module->snapshotIndex.load(std::memory_order_acquire);
			s = module->snapshots[idx];
		}

		NVGcontext* vg = args.vg;
		float w = box.size.x;
		float h = box.size.y;

		nvgBeginPath(vg);
		nvgRoundedRect(vg, 1.f, 1.f, w - 2.f, h - 2.f, mm2px(2.f));
		nvgFillColor(vg, nvgRGB(0x03, 0x0d, 0x0e));
		nvgFill(vg);
		nvgStrokeColor(vg, s.recording ? nvgRGB(0xe8, 0x5f, 0x4a) : nvgRGB(0x4b, 0x7a, 0x7b));
		nvgStrokeWidth(vg, s.recording ? 2.2f : 1.2f);
		nvgStroke(vg);

		float margin = mm2px(3.f);
		float top = mm2px(3.f);
		float railY = h * 0.55f;
		float railL = margin + mm2px(9.f);
		float railR = w - margin - mm2px(9.f);

		// Tape reels.
		float reelR = mm2px(5.2f);
		float reelLX = margin + reelR;
		float reelRX = w - margin - reelR;
		float reelY = h * 0.5f;
		for (float x : {reelLX, reelRX}) {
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
		nvgFillColor(vg, s.reelMode ? nvgRGB(0x7d, 0x5a, 0x38) : nvgRGB(0x2d, 0x76, 0x7a));
		nvgFill(vg);

		if (!s.reelMode) {
			// Gene window and playhead within the current splice.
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

		// Text.
		std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/DejaVuSans.ttf"));
		if (!font)
			return;
		nvgFontFaceId(vg, font->handle);
		nvgFontSize(vg, mm2px(2.7f));
		nvgFillColor(vg, nvgRGB(0xb8, 0xc9, 0xc9));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
		std::string line1;
		if (s.reelMode) {
			int slots = s.reelBankCount + 1;
			if (s.reelSelect >= s.reelBankCount)
				line1 = string::f("REEL MODE  NEW REEL  %d/%d", s.reelSelect + 1, slots);
			else
				line1 = string::f("REEL MODE  SLOT %02d/%02d", s.reelSelect + 1, slots);
		}
		else {
			line1 = string::f("REEL 01  SPLICE %02d/%02d", current + 1, count);
		}
		nvgText(vg, margin, top, line1.c_str(), NULL);

		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
		std::string speed;
		if (s.timeStretch)
			speed = string::f("STRETCH %.2fx", s.stretchFactor);
		else if (std::fabs(s.speed) < 0.001f)
			speed = "STOP";
		else
			speed = string::f("%.2fx %s", std::fabs(s.speed), s.speed < 0.f ? "REV" : "FWD");
		nvgText(vg, w - margin, top, speed.c_str(), NULL);

		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM);
		nvgFillColor(vg, s.recording ? nvgRGB(0xff, 0x8b, 0x6e) : nvgRGB(0x5f, 0x86, 0x87));
		const char* mode = s.reelMode ? "REEL MODE" : (s.recording ? "RECORD" : (s.armed ? "ARMED" : (s.playing ? "PLAY" : "STOPPED")));
		nvgText(vg, margin, h - mm2px(2.f), mode, NULL);

		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BOTTOM);
		std::string right = string::f("%d GENE%s", s.activeVoices, s.activeVoices == 1 ? "" : "S");
		if (s.timeStretch)
			right += "  TS";
		if (s.clockConnected)
			right += "  CLK";
		nvgText(vg, w - margin, h - mm2px(2.f), right.c_str(), NULL);
	}
};

ReelweaveWidget::ReelweaveWidget(Reelweave* module) {
	reelweave = module;
	setModule(module);
	setPanel(createPanel(asset::plugin(pluginInstance, "res/Reelweave.svg")));

	addChild(createWidget<ScrewSilver>(Vec(8, 8)));
	addChild(createWidget<ScrewSilver>(Vec(box.size.x - 8, 8)));
	addChild(createWidget<ScrewSilver>(Vec(8, box.size.y - 8)));
	addChild(createWidget<ScrewSilver>(Vec(box.size.x - 8, box.size.y - 8)));

	PanelLabels* labels = createWidget<PanelLabels>(Vec(0, 0));
	labels->setSize(box.size);
	addChild(labels);

	display = createWidget<TapeDisplay>(P(28.f, 20.f));
	display->module = module;
	display->setSize(mm2px(Vec(66.f, 27.f)));
	addChild(display);

	addParam(createParamCentered<Davies1900hLargeBlackKnob>(P(18, 60), module, Reelweave::GENE_PARAM));
	addParam(createParamCentered<Davies1900hLargeBlackKnob>(P(43, 60), module, Reelweave::SOS_PARAM));
	addParam(createParamCentered<RoundHugeBlackKnob>(P(68, 60), module, Reelweave::VARI_PARAM));
	addParam(createParamCentered<Davies1900hLargeBlackKnob>(P(96, 60), module, Reelweave::MORPH_PARAM));
	addParam(createParamCentered<Davies1900hLargeBlackKnob>(P(18, 84), module, Reelweave::SLIDE_PARAM));
	addParam(createParamCentered<Davies1900hLargeBlackKnob>(P(96, 84), module, Reelweave::ORGANIZE_PARAM));
	addParam(createParamCentered<Trimpot>(P(31, 60), module, Reelweave::GENE_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(P(68, 73), module, Reelweave::VARI_ATT_PARAM));
	addParam(createParamCentered<Trimpot>(P(31, 84), module, Reelweave::SLIDE_ATT_PARAM));

	addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<RedLight>>>(P(42, 98.5), module, Reelweave::REC_BUTTON_PARAM, Reelweave::REC_LIGHT));
	addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<YellowLight>>>(P(58, 98.5), module, Reelweave::SPLICE_BUTTON_PARAM, Reelweave::SPLICE_LIGHT));
	addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<GreenLight>>>(P(74, 98.5), module, Reelweave::SHIFT_BUTTON_PARAM, Reelweave::SHIFT_LIGHT));

	addInput(createInputCentered<PJ301MPort>(P(9, 32), module, Reelweave::AUDIO_L_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(19, 32), module, Reelweave::AUDIO_R_INPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(103, 32), module, Reelweave::AUDIO_L_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(113, 32), module, Reelweave::AUDIO_R_OUTPUT));

	addInput(createInputCentered<PJ301MPort>(P(12, 112.5), module, Reelweave::SOS_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(26, 112.5), module, Reelweave::GENE_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(40, 112.5), module, Reelweave::VARI_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(54, 112.5), module, Reelweave::MORPH_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(68, 112.5), module, Reelweave::SLIDE_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(82, 112.5), module, Reelweave::ORGANIZE_CV_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(96, 112.5), module, Reelweave::CLOCK_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(110, 112.5), module, Reelweave::PLAY_INPUT));

	addInput(createInputCentered<PJ301MPort>(P(12, 122.0), module, Reelweave::REC_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(26, 122.0), module, Reelweave::SPLICE_INPUT));
	addInput(createInputCentered<PJ301MPort>(P(40, 122.0), module, Reelweave::SHIFT_INPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(54, 122.0), module, Reelweave::CV_OUTPUT));
	addOutput(createOutputCentered<PJ301MPort>(P(68, 122.0), module, Reelweave::EOSG_OUTPUT));
}

void ReelweaveWidget::step() {
	if (reelweave) {
		int idx = reelweave->snapshotIndex.load(std::memory_order_acquire);
		UiSnapshot s = reelweave->snapshots[idx];

		if (!reelUiInitialized) {
			reelUiInitialized = true;
			lastReelDeleteRequest = s.reelDeleteRequest;
		}

		if (s.reelMode) {
			if (!wasReelMode) {
				wasReelMode = true;
				lastPreviewSlot = s.reelSelect;
			}
			else if (s.reelSelect != lastPreviewSlot) {
				lastPreviewSlot = s.reelSelect;
				reelweave->previewReelSlot(s.reelSelect);
			}
		}
		else if (wasReelMode) {
			wasReelMode = false;
			reelweave->commitReelSlot(lastPreviewSlot);
			lastPreviewSlot = -1;
		}

		if (s.reelDeleteRequest != lastReelDeleteRequest) {
			lastReelDeleteRequest = s.reelDeleteRequest;
			reelweave->deleteReelSlot(s.reelSelect);
			lastPreviewSlot = -1;
		}

		reelweave->unloadRetired();
	}
	ModuleWidget::step();
}

void ReelweaveWidget::appendContextMenu(Menu* menu) {
	if (!reelweave)
		return;
	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Reel"));

	menu->addChild(createMenuItem("Load reel (WAV)", "", [=]() {
		char* path = osdialog_file(OSDIALOG_OPEN, NULL, NULL, NULL);
		if (!path)
			return;
		std::string error;
		if (!reelweave->loadReelFromPath(path, error))
			osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, ("Could not load reel:\n" + error).c_str());
		std::free(path);
	}));

	menu->addChild(createMenuItem("Save reel as WAV", "", [=]() {
		char* path = osdialog_file(OSDIALOG_SAVE, NULL, "reel.wav", NULL);
		if (!path)
			return;
		std::string out = path;
		std::free(path);
		if (out.size() < 4 || out.substr(out.size() - 4) != ".wav")
			out += ".wav";
		std::string error;
		if (!reelweave->saveReelToPath(out, error))
			osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, ("Could not save reel:\n" + error).c_str());
	}));

	menu->addChild(createMenuItem("Clear reel", "", [=]() {
		if (osdialog_message(OSDIALOG_INFO, OSDIALOG_OK_CANCEL, "Clear the current reel and all splices?") == 1)
			reelweave->clearReel();
	}));

	menu->addChild(createBoolPtrMenuItem("Embed reel in patch", "", &reelweave->embedAudio));

	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("Input"));
	menu->addChild(createIndexPtrSubmenuItem("Input gain",
		{"Low (-3 dB)", "Modular (0 dB)", "Medium (+6 dB)", "High (+12 dB)"},
		&reelweave->inputGainStep));
	menu->addChild(createBoolPtrMenuItem("Record input only", "", &reelweave->inputOnly));

	menu->addChild(new MenuSeparator);
	menu->addChild(createSubmenuItem("Reel bank", "", [=](Menu* submenu) {
		for (int i = 0; i < (int) reelweave->reelPaths.size(); i++) {
			std::string label = string::f("%02d  %s", i + 1, reelweave->reelPaths[i].empty() ? "New reel" : system::getFilename(reelweave->reelPaths[i]).c_str());
			submenu->addChild(createMenuItem(label, "", [=]() {
				reelweave->previewReelSlot(i);
			}));
		}
		submenu->addChild(new MenuSeparator);
		submenu->addChild(createMenuItem("New reel slot", "", [=]() {
			reelweave->previewReelSlot((int) reelweave->reelPaths.size());
		}));
		submenu->addChild(createMenuItem("Delete current slot", "", [=]() {
			reelweave->deleteReelSlot(reelweave->activeReelSlot);
		}));
	}));

	menu->addChild(new MenuSeparator);
	menu->addChild(createMenuLabel("About"));
	menu->addChild(createMenuLabel("Independent tape/microsound instrument."));
	menu->addChild(createMenuLabel("Not affiliated with any hardware manufacturer."));
}

} // namespace tapefield
