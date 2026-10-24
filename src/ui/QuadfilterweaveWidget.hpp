#pragma once

#include <rack.hpp>

#include "../Quadfilterweave.hpp"

namespace tapefield {

struct QuadfilterweaveWidget : rack::app::ModuleWidget {
	Quadfilterweave* module = nullptr;

	explicit QuadfilterweaveWidget(Quadfilterweave* module);
	void appendContextMenu(rack::ui::Menu* menu) override;
};

} // namespace tapefield
