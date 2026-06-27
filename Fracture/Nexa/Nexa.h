#pragma once
#include "../framework.h"

namespace Nexa
{
    inline FPlaylistData PlaylistData = FPlaylistData();
    inline int StartingPlayers = 0;

    inline void SetPlaylistData(FPlaylistData Data)
    {
        PlaylistData = Data;
    }

    inline void SetStartingPlayers(int Players)
    {
        StartingPlayers = Players;
    }
}