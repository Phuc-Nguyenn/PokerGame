#pragma once

#include "HttpPlayer.hpp"
#include "PlayerStub.hpp"
#include "detail/PlayerRegistryDetail.hpp"

namespace poker {

using PlayerRegistry = detail::PlayerRegistryImpl<HttpPlayer, PlayerStub>;

}

namespace poker::config {
	
using PlayerConfig = PlayerRegistry::ConfigVariant;

}