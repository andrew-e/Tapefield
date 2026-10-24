#pragma once

#include <rack.hpp>

#include "../Spectraweave.hpp"

namespace tapefield {

struct SpectraweaveWidget : rack::app::ModuleWidget {
	Spectraweave* module = nullptr;

	explicit SpectraweaveWidget(Spectraweave* module);
	void appendContextMenu(rack::ui::Menu* menu) override;
};

} // namespace tapefield
