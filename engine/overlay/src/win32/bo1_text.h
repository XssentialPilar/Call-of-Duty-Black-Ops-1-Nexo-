#pragma once
#include "bo1_locale_api.h"
#include <cstring>

// No library lookup in the client. Only use the verified provider passed by
// BO1Host. Reads are lock free and return immutable process-lifetime strings.
namespace NexoText {
static bool prepare(int column){
    const auto *api=NexoLocale::service;
    return api && column>=0 && column<14 && (api->available()&(1u<<column));
}
static const char *find(int column,const char *name){
    const auto *api=NexoLocale::service;
    return api && column>=0?api->text(unsigned(column),name):nullptr;
}
static const char *literal(int column,const char *en){
    if(column<0 || !en || !*en || static_cast<unsigned char>(*en)>=128)return nullptr;
    char name[1026]={'#'};
    size_t i=0;
    for(;en[i];++i){
        if(i>=sizeof(name)-2 || static_cast<unsigned char>(en[i])>=128)return nullptr;
        name[i+1]=en[i];
    }
    name[i+1]=0;
    return find(column,name);
}
}
