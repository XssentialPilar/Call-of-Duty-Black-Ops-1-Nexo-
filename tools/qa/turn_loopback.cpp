// Standalone test utility only. No public binding or persistent credentials.
#define JUICE_STATIC
#include <juice/juice.h>
#include <cstdio>
#include <cstdlib>
int main(){
    auto secret=std::getenv("NEXO_TEST_TURN_PASSWORD");
    if(!secret || !*secret)return 2;
    juice_set_log_level(JUICE_LOG_LEVEL_ERROR);
    juice_server_credentials_t cred={"local-lab",secret,24};
    juice_server_config_t cfg{};
    cfg.bind_address=cfg.external_address="127.0.0.1";
    if(auto port=std::getenv("NEXO_TEST_RESTART_PORT")){
        const int n=std::atoi(port);
        if(n<1024 || n>65535)return 4;
        cfg.port=static_cast<uint16_t>(n);
    }
    cfg.max_allocations=24;cfg.max_peers=32;cfg.realm="loopback";
    const bool host=std::getenv("NEXO_TEST_TURN_HOST")!=nullptr;
    auto test=std::getenv("NEXO_TEST_REFRESH");
    const int bank=test?(std::getenv("NEXO_QA_LAN") && std::getenv("NEXO_QA_LAN")[0]=='M'?500:1000):0;
    cfg.relay_port_range_begin=bank+(host?42000:42250);
    cfg.relay_port_range_end=bank+(host?42249:42499);
    cfg.credentials=&cred;cfg.credentials_count=1;
    auto srv=juice_server_create(&cfg);
    if(!srv)return 3;
    printf("%u\n",unsigned(juice_server_get_port(srv)));fflush(stdout);
    getchar();juice_server_destroy(srv);
    return 0;
}
