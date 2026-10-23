#pragma once

#include <rack.hpp>

#include "../Wobbleweave.hpp"

namespace tapefield {

struct WobbleweaveWidget : rack::app::ModuleWidget {
	Wobbleweave* module = nullptr;

	explicit WobbleweaveWidget(Wobbleweave* module);
	void appendContextMenu(rack::ui::Menu* menu) override;
};

} // namespace tapefield
