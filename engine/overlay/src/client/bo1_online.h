#pragma once
#include <string>
#include <vector>
namespace NexoOnline {
struct Row {
    std::string name, map, mode;
    int players=0, capacity=0;
    bool locked=false;
};
struct Friend {
    std::string name, game;
};
struct Results {
    std::vector<Row> servers;
    std::vector<Friend> friends;
    std::string profile;
    unsigned stamp=0;
    bool valid=false, friendsValid=false;
};
bool refresh(const char *profile=nullptr);
bool poll(Results &out);
bool pending();
bool launch();
bool copyName(const char *name);
bool setup();
}
