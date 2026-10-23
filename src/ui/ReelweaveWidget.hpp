#pragma once

#include <rack.hpp>

#include "../Reelweave.hpp"

namespace tapefield {

struct TapeDisplay;

struct ReelweaveWidget : rack::app::ModuleWidget {
	Reelweave* reelweave = nullptr;
	TapeDisplay* display = nullptr;
	int lastPreviewSlot = -1;
	bool wasReelMode = false;
	uint32_t lastReelDeleteRequest = 0;
	bool reelUiInitialized = false;

	explicit ReelweaveWidget(Reelweave* module);
	void appendContextMenu(rack::ui::Menu* menu) override;
	void step() override;
};

} // namespace tapefield
