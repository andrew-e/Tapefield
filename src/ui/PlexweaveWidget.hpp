#pragma once

#include <rack.hpp>

#include "../Plexweave.hpp"

namespace tapefield {

struct PlexweaveWidget : rack::app::ModuleWidget {
	Plexweave* module = nullptr;

	explicit PlexweaveWidget(Plexweave* module);
	void appendContextMenu(rack::ui::Menu* menu) override;
};

} // namespace tapefield
