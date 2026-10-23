#include "plugin.hpp"
#include "Reelweave.hpp"
#include "Plexweave.hpp"
#include "Wobbleweave.hpp"
#include "Mimeoweave.hpp"


Plugin* pluginInstance;


void init(Plugin* p) {
	pluginInstance = p;
	p->addModel(tapefield::modelReelweave);
	p->addModel(tapefield::modelPlexweave);
	p->addModel(tapefield::modelWobbleweave);
	p->addModel(tapefield::modelMimeoweave);
}
