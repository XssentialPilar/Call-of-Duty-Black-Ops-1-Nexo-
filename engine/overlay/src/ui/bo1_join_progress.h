#pragma once

// Included beside the native lobby (after bo1_p2p.h and bo1_secure.h).
// Stages are evidence, not a fraction of the timeout. Only pollGuest can
// promote an authenticated, fresh roster to the lobby page.
namespace JoinProgress {
enum class Stage { Route, Challenge, Renewing, Discovery, Deriving, Handshake, Roster };
struct Snapshot {
    Stage stage;
    unsigned attempt,seconds;
    float fractionLeft;
    int segment() const {
        switch(stage){
            case Stage::Route:case Stage::Challenge:case Stage::Renewing:return 1;
            case Stage::Roster:return 3;
            default:return 2;
        }
    }
    const char *title(bool es) const {
        switch(stage){
            case Stage::Route:return es?"Buscando una ruta al anfitrion...":"Finding a route to the host...";
            case Stage::Challenge:return es?"El anfitrion respondio. Verificando ruta...":"Host replied. Verifying the route...";
            case Stage::Renewing:return es?"Renovando la ruta...":"Refreshing the route...";
            case Stage::Discovery:return es?"Consultando la seguridad de la sala...":"Requesting room security settings...";
            case Stage::Deriving:return es?"Procesando la clave...":"Processing the password...";
            case Stage::Handshake:return es?"Verificando la conexion cifrada...":"Verifying the encrypted connection...";
            case Stage::Roster:return es?"Solicitando la lista de jugadores...":"Requesting the player list...";
        }
        return "";
    }
};
inline Snapshot snapshot(const NexoLan::Ice::JoinClock &clock,unsigned now,Stage stage){
    const auto left=clock.remaining(now);
    return {stage,clock.retrying?2u:1u,(left+999u)/1000u,float(left)/float(clock.budget())};
}
inline Stage route(NexoLan::Ice::Phase phase,bool reply){
    if(phase==NexoLan::Ice::Phase::Failed)return Stage::Renewing;
    return reply || phase==NexoLan::Ice::Phase::Connected ? Stage::Challenge : Stage::Route;
}
inline Stage verify(NexoLan::SecureState state,bool requested){
    using NexoLan::SecureState;
    if(state==SecureState::Ready && requested)return Stage::Roster;
    if(state==SecureState::Deriving)return Stage::Deriving;
    if(state==SecureState::Handshake || state==SecureState::Ready)return Stage::Handshake;
    return Stage::Discovery;
}
constexpr float edge=275.f,barY=195.f,actionsY=199.f;
inline bool cancelHit(float x,float y){
    return x>=-edge && x< -187 && y>=actionsY && y<actionsY+20;
}
inline bool reverseHit(float x,float y){
    return x>=105 && x<edge && y>=actionsY && y<actionsY+20;
}
}
