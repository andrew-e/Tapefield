#include "plugin.hpp"
#include "Reelweave.hpp"
#include "Plexweave.hpp"
#include "Wobbleweave.hpp"
#include "Mimeoweave.hpp"
#include "Spectraweave.hpp"
#include "Quadfilterweave.hpp"
#include "Jumbleweave.hpp"


Plugin* pluginInstance;


void init(Plugin* p) {
	pluginInstance = p;
	p->addModel(tapefield::modelReelweave);
	p->addModel(tapefield::modelPlexweave);
	p->addModel(tapefield::modelWobbleweave);
	p->addModel(tapefield::modelMimeoweave);
	p->addModel(tapefield::modelSpectraweave);
	p->addModel(tapefield::modelQuadfilterweave);
	p->addModel(tapefield::modelJumbleweave);
}
