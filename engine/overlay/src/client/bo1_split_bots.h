#pragma once

// Private Match, Combat Training, local split and network rooms each own
// their settings. A network plan is frozen only when the host starts a map.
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

    // Even a LAN host playing alone must leave a place for a remote guest.
    // A player in the lobby and the same player's route are one reservation.
    inline int reservedPeople(int locals, int visitors, int routes, int requested)
    {
        if (locals < 1 || locals > 4 || visitors < 0 || routes < 0 ||
            visitors > 18 - locals || routes > 18 - locals) return 18;
        const int remote = visitors > routes ? visitors : routes;
        const int present = locals + (remote ? remote : 1);
        return requested > present ? clamp(requested, 18) : present;
    }

    inline Limits roomLimits(int humans)
    {
        if (humans < 2 || humans > 18) return {};
        // Allow people to play alongside P1. Never allocate more than nine
        // slots on either side, even after a late change to the lobby size.
        return {clamp(9 - humans, 8), clamp(18 - humans, 9), 18 - humans};
    }

    inline Plan resolveRoom(bool teams, int locals, int humans, int friendly,
                            int enemy, int total, bool together)
    {
        if (locals < 1 || locals > 4 || humans <= locals) return {};
        const auto cap = roomLimits(humans);
        if (!teams) return {0, 0, clamp(total, cap.total), false};
        const int opponents = clamp(enemy, cap.enemy);
        return {clamp(friendly, cap.friendly), opponents, 0, locals > 1 && together && opponents > 0};
    }

    bool teamMode(const char *gametype);
    int lobbySeats();
    int roomHumans();
    void prepareRoom(int locals, int humans, const char *gametype);
    Plan selection(int seats, const char *gametype);
    Plan match();
}
