#pragma once
#include "../framework.h"

namespace Nexa::Classes
{
    inline std::vector<std::pair<int, int>> PlacementScores;

    struct FFortTournamentWindow {
        string WindowId;
        int Round;
        bool TBD;
        bool CanLiveSpectate;
        string Start;
        string End;
    };

    struct FFortTournament {
        string EventId;
        string DisplayId;
        FFortTournamentWindow Window;
    };

    struct FFortScoringValue {
        int Value;
        int Points;
        bool Multiply;
    };

    struct FFortScoring {
        string Stat;
        string Type;
        std::vector<FFortScoringValue> Values;
    };

    inline FFortTournament ActiveTournament{};
}