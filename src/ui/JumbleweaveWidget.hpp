#pragma once

#include <rack.hpp>

#include "../Jumbleweave.hpp"

namespace tapefield {

struct JumbleweaveWidget : rack::app::ModuleWidget {
	Jumbleweave* module = nullptr;

	explicit JumbleweaveWidget(Jumbleweave* module);
	void appendContextMenu(rack::ui::Menu* menu) override;
};

} // namespace tapefield
