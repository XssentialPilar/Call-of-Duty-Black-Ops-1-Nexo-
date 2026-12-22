// Shared by the HTTPS directory and the encrypted room transport.
// Include inside the respective implementation namespace after WinHTTP.
constexpr DWORD tls12=WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
constexpr DWORD tls13=WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
constexpr DWORD anonymous=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION;
struct HttpInfo {
    DWORD status=0,protocol=0;
};
static bool option(HINTERNET h,DWORD id,DWORD value){
    return WinHttpSetOption(h,id,&value,sizeof value)!=FALSE;
}
static bool unsupported(DWORD error){
    return error==ERROR_WINHTTP_INVALID_OPTION || error==ERROR_NOT_SUPPORTED;
}
template<class SetProtocols>
static bool setProtocols(SetProtocols set){
    // One negotiation, never retry after a network or certificate failure.
    // Only a local rejection of the 1.3 flag permits the older 1.2-only mask.
    const DWORD error=set(tls12|tls13);
    if(!error)return true;
    return (error==ERROR_INVALID_PARAMETER || error==ERROR_NOT_SUPPORTED)
        && set(tls12)==ERROR_SUCCESS;
}
static bool secureSession(HINTERNET session){
    if(!setProtocols([&](DWORD mask)->DWORD{
        return option(session,WINHTTP_OPTION_SECURE_PROTOCOLS,mask)?ERROR_SUCCESS:GetLastError();
    }))return false;
    // Older WinHTTP versions lack this option. The explicit TLS mask is still
    // mandatory on those systems and cannot enable TLS 1.0 or 1.1.
    if(!option(session,WINHTTP_OPTION_DISABLE_SECURE_PROTOCOL_FALLBACK,TRUE) &&
       !unsupported(GetLastError()))return false;
    return WinHttpSetTimeouts(session,4000,4000,4000,6000)!=FALSE;
}
static bool requestPolicy(HINTERNET request){
    // No security exceptions. Leave certificate chain, name, usage and time
    // checks to Schannel and request revocation checks as well.
    return option(request,WINHTTP_OPTION_AUTOLOGON_POLICY,WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH)
        && option(request,WINHTTP_OPTION_DISABLE_FEATURE,anonymous)
        && option(request,WINHTTP_OPTION_REDIRECT_POLICY,WINHTTP_OPTION_REDIRECT_POLICY_NEVER)
        && option(request,WINHTTP_OPTION_ENABLE_FEATURE,WINHTTP_ENABLE_SSL_REVOCATION)
        && option(request,WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE,32*1024)
        && WinHttpSetOption(request,WINHTTP_OPTION_CLIENT_CERT_CONTEXT,WINHTTP_NO_CLIENT_CERT_CONTEXT,0);
}
static bool checkProtocol(HINTERNET request,HttpInfo &info){
    WINHTTP_SECURITY_INFO tls{};
    DWORD len=sizeof tls;
    if(!WinHttpQueryOption(request,WINHTTP_OPTION_SECURITY_INFO,&tls,&len))
        return unsupported(GetLastError()); // Before Windows 10 2004, rely on the explicit mask.
    if(len!=sizeof tls)return false;
    info.protocol=tls.ConnectionInfo.dwProtocol;
    return info.protocol==SP_PROT_TLS1_2_CLIENT || info.protocol==SP_PROT_TLS1_3_CLIENT;
}
