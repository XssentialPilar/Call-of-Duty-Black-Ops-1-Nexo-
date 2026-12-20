#pragma once

// The private lobby and Combat Training own their own settings. Only a
// confirmed local split lobby can create one of these match plans.
namespace SplitBots
{
    struct Plan
    {
        int friendly, enemy, total;
        bool joinHost;

        int count() const { return friendly + enemy + total; }
    };

    inline int clamp(int value, int limit)
    {
        return value < 0 || limit < 0 ? 0 : value > limit ? limit : value;
    }

    struct Limits
    {
        int friendly, enemy, total;
    };

    inline Limits limits(int seats, int capacity)
    {
        if (seats < 2 || seats > 4 || capacity < seats) return {};
        // Same 9v9 ceiling as private MP. Reserve every local seat before
        // filling either side, even if a player joins after configuring bots.
        int side = clamp(capacity / 2, 9);
        return {clamp(side - seats, 8), clamp(capacity - seats, side), clamp(capacity, 18) - seats};
    }

    inline Plan resolve(bool teams, int seats, int capacity, int friendly, int enemy,
                        int total, bool together)
    {
        const Limits cap = limits(seats, capacity);
        if (!teams) return {0, 0, clamp(total, cap.total), false};
        const int opponents = clamp(enemy, cap.enemy);
        return {clamp(friendly, cap.friendly), opponents, 0, together && opponents > 0};
    }

    bool teamMode(const char *gametype);
    int lobbySeats();
    Plan selection(int seats, const char *gametype);
    Plan match();
}
