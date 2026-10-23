#pragma once

#include <rack.hpp>

#include "../Reelweave.hpp"

namespace tapefield {

struct TapeDisplay;

struct ReelweaveWidget : rack::app::ModuleWidget {
	Reelweave* reelweave = nullptr;
	TapeDisplay* display = nullptr;

	explicit ReelweaveWidget(Reelweave* module);
	void appendContextMenu(rack::ui::Menu* menu) override;
};

} // namespace tapefield
