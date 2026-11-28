#pragma once

#include <memory>
#include <vector>

namespace poker {

class PlayerBase;
class PlayerSnapshot;

namespace types {

using PlayerContainer = std::vector<std::unique_ptr<PlayerBase>>;
using PlayerPtrContainer = std::vector<PlayerBase *>;
using ConstPlayerPtrContainer = std::vector<const PlayerBase *>;
using PlayerSnapshotContainer = std::vector<PlayerSnapshot>;



} // namespace types
} // namespace poker