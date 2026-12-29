// Windows CNG holds the private RSA key. Only its public component is
// included in a pass. Never read adapter addresses for access control.
constexpr unsigned rsaBytes=384, rsaBlob=sizeof(BCRYPT_RSAKEY_BLOB)+3+rsaBytes;
using PublicKey=std::array<Byte,rsaBlob>;

using ReturnKey=std::array<Byte,16>;
static bool randomBytes(void* dst,unsigned n){
    return BCryptGenRandom(nullptr,static_cast<Byte*>(dst),n,BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0;
}
bool digest(const void *bytes,unsigned length,Secret &out){
    BCRYPT_ALG_HANDLE provider=nullptr;
    if(BCryptOpenAlgorithmProvider(&provider,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    const auto result=BCryptHash(provider,nullptr,0,(PUCHAR)bytes,length,out.data(),32);
    BCryptCloseAlgorithmProvider(provider,0);
    return result>=0;
}
struct Device {
    NCRYPT_PROV_HANDLE provider=0;
    NCRYPT_KEY_HANDLE key=0;
    PublicKey pub{};
    ~Device(){if(key)NCryptFreeObject(key);if(provider)NCryptFreeObject(provider);}
    bool create(){
        if(NCryptOpenStorageProvider(&provider,MS_KEY_STORAGE_PROVIDER,0))return false;
        const wchar_t *name=NexoVersion::deviceKey;
#ifdef NEXO_TEST_KEY
        name=nullptr;
#endif
        SECURITY_STATUS s=name?NCryptOpenKey(provider,&key,name,0,NCRYPT_SILENT_FLAG):NTE_BAD_KEYSET;
        if(s==NTE_BAD_KEYSET || s==NTE_NOT_FOUND){
            if(NCryptCreatePersistedKey(provider,&key,NCRYPT_RSA_ALGORITHM,name,0,0))return false;
            DWORD bits=3072,policy=0,usage=NCRYPT_ALLOW_DECRYPT_FLAG;
            if(NCryptSetProperty(key,NCRYPT_LENGTH_PROPERTY,(PBYTE)&bits,sizeof bits,0) ||
               NCryptSetProperty(key,NCRYPT_EXPORT_POLICY_PROPERTY,(PBYTE)&policy,sizeof policy,0) ||
               NCryptSetProperty(key,NCRYPT_KEY_USAGE_PROPERTY,(PBYTE)&usage,sizeof usage,0) ||
               NCryptFinalizeKey(key,NCRYPT_SILENT_FLAG))return false;
        }else if(s)return false;
        DWORD written=0,policy=1;
        return !NCryptGetProperty(key,NCRYPT_EXPORT_POLICY_PROPERTY,(PBYTE)&policy,sizeof policy,&written,0) &&
               written==sizeof policy && !policy &&
               !NCryptExportKey(key,0,BCRYPT_RSAPUBLIC_BLOB,nullptr,pub.data(),rsaBlob,&written,0) && written==rsaBlob;
    }
};
struct Credential {
    Device device;
    std::atomic<int> ready{0};
};
void CALLBACK prepareDevice(PTP_CALLBACK_INSTANCE,void *param){
    std::unique_ptr<std::shared_ptr<Credential>> job(static_cast<std::shared_ptr<Credential>*>(param));
    (*job)->ready=(*job)->device.create()?1:-1;
}
static bool validKey(const PublicKey &pub){
    BCRYPT_RSAKEY_BLOB h{};
    std::memcpy(&h,pub.data(),sizeof h);
    return h.Magic==BCRYPT_RSAPUBLIC_MAGIC && h.BitLength==3072 && h.cbPublicExp==3 &&
        h.cbModulus==rsaBytes && !h.cbPrime1 && !h.cbPrime2 &&
        pub[sizeof h]==1 && !pub[sizeof h+1] && pub[sizeof h+2]==1 &&
        (pub[sizeof h+3]&128) && (pub.back()&1);
}
struct Pass {
    PublicKey pub{};
    Secret challenge{},proof[2]{};
};
static_assert(sizeof(Pass)==rsaBlob+96);
// A public, per-request routing tag keeps another guest's valid link
// from consuming a paste attempt. OAEP validates the full challenge.
struct Invitation {
    Byte tag[12];
    std::array<Byte,rsaBytes> sealed;
};
static_assert(sizeof(Invitation)==12+rsaBytes);
struct Ticket {
    Byte payload[rsaBytes-66]{};
    ~Ticket(){SecureZeroMemory(payload,sizeof payload);}
};
using Sealed=std::array<Byte,rsaBytes>;
bool seal(const Pass &pass,Ticket &ticket,unsigned size,Sealed &out){
    if(size>sizeof ticket.payload || !validKey(pass.pub))return false;
    BCRYPT_ALG_HANDLE rsa=nullptr;
    BCRYPT_KEY_HANDLE key=nullptr;
    if(BCryptOpenAlgorithmProvider(&rsa,BCRYPT_RSA_ALGORITHM,nullptr,0)<0)return false;
    ULONG written=0;
    BCRYPT_OAEP_PADDING_INFO pad{BCRYPT_SHA256_ALGORITHM,(PUCHAR)pass.challenge.data(),32};
    bool ok=BCryptImportKeyPair(rsa,nullptr,BCRYPT_RSAPUBLIC_BLOB,&key,(PUCHAR)pass.pub.data(),rsaBlob,0)>=0 &&
        BCryptEncrypt(key,ticket.payload,size,&pad,nullptr,0,out.data(),rsaBytes,&written,BCRYPT_PAD_OAEP)>=0 &&
        written==rsaBytes;
    if(key)BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(rsa,0);
    return ok;
}
bool unseal(const Pass &pass,Device &device,Sealed &in,Ticket &out,DWORD &n){
    BCRYPT_OAEP_PADDING_INFO pad{BCRYPT_SHA256_ALGORITHM,(PUCHAR)pass.challenge.data(),32};
    return !NCryptDecrypt(device.key,in.data(),rsaBytes,&pad,out.payload,sizeof out.payload,&n,
        NCRYPT_PAD_OAEP_FLAG|NCRYPT_SILENT_FLAG) && n<=sizeof out.payload;
}
// One independent return key inside each OAEP envelope, a fresh IV per copy.
// The IV and tag prefix the ciphertext. Neither ICE password goes into a URL in the clear.
template<size_t Length>
bool response(bool encrypt,std::array<Byte,Length> &key,Byte *wire,Byte *plain,unsigned size,const char *context=nullptr){
    static_assert(Length==16 || Length==32);
    if(encrypt && !randomBytes(wire,12))return false;
    BCRYPT_ALG_HANDLE aes=nullptr;
    BCRYPT_KEY_HANDLE handle=nullptr;
    if(BCryptOpenAlgorithmProvider(&aes,BCRYPT_AES_ALGORITHM,nullptr,0)<0)return false;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce=wire;info.cbNonce=12;info.pbTag=wire+12;info.cbTag=16;
    if(context){
        info.pbAuthData=(PUCHAR)context;
        info.cbAuthData=ULONG(std::strlen(context));
    }
    ULONG n=0;
    const bool ok=BCryptSetProperty(aes,BCRYPT_CHAINING_MODE,(PUCHAR)BCRYPT_CHAIN_MODE_GCM,sizeof(BCRYPT_CHAIN_MODE_GCM),0)>=0 &&
        BCryptGenerateSymmetricKey(aes,&handle,nullptr,0,key.data(),ULONG(key.size()),0)>=0 &&
        (encrypt?BCryptEncrypt(handle,plain,size,&info,nullptr,0,wire+28,size,&n,0):
                 BCryptDecrypt(handle,wire+28,size,&info,nullptr,0,plain,size,&n,0))>=0 && n==size;
    if(handle)BCryptDestroyKey(handle);
    BCryptCloseAlgorithmProvider(aes,0);
    return ok;
}
const char *prefix(const char *kind,char (&s)[40]){
    std::snprintf(s,sizeof s,"%s%s/%s/",NexoVersion::scheme,zombies?"zm":"mp",kind);
    return s;
}
// This is a bearer capability. Anyone with the COMPLETE invitation can
// open it. Never send the fragment to the bridge, log it or use it as
// evidence of the sender's identity. Authority stays with the live host.
constexpr unsigned maxEnvelopePlain=sizeof(Pass);
constexpr unsigned wrapOverhead=12+16; // CNG GCM nonce + authentication tag
constexpr unsigned fragmentChars=43;   // 256 random bits in unpadded base64url
static_assert(40+4*((maxEnvelopePlain+wrapOverhead+2)/3)+1+fragmentChars+1<=maxCode);
static bool base64Url(const Byte *data,unsigned n,char *out,DWORD space){
    if(!CryptBinaryToStringA(data,n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,out,&space))return false;
    for(char *c=out;*c;++c){
        if(*c=='+')*c='-';else if(*c=='/')*c='_';else if(*c=='='){*c=0;break;}
    }
    return true;
}
static bool readUrl(const char *in,size_t n,Byte *out,DWORD &capacity){
    if(!n || n>maxCode-4 || n%4==1)return false;
    char copy[maxCode]{},canonical[maxCode]{};
    Wipe wipe{copy,sizeof copy},erase{canonical,sizeof canonical};
    for(size_t j=0;j<n;++j){
        char c=in[j];
        if(c=='-')c='+';else if(c=='_')c='/';else if(!letterOrDigit(c))return false;
        copy[j]=c;
    }
    size_t padded=n;
    while(padded%4)copy[padded++]='=';
    return CryptStringToBinaryA(copy,DWORD(padded),CRYPT_STRING_BASE64,out,&capacity,nullptr,nullptr) &&
        base64Url(out,capacity,canonical,sizeof canonical) && std::strlen(canonical)==n &&
        !std::memcmp(canonical,in,n);
}
bool linkText(const char *kind,const void *value,unsigned size,char *out){
    if(!value || !out || !size || size>maxEnvelopePlain)return false;
    char aad[40]{},url[maxCode]{};
    Wipe clear{url,sizeof url};
    prefix(kind,aad);
    const auto offset=std::strlen(aad);
    std::memcpy(url,aad,offset);
    Secret key{};
    Byte wire[maxEnvelopePlain+wrapOverhead]{};
    Wipe scrub{key.data(),key.size()},clean{wire,sizeof wire};
    if(!randomBytes(key.data(),unsigned(key.size())) ||
       !response(true,key,wire,(Byte*)value,size,aad) ||
       !base64Url(wire,size+wrapOverhead,url+offset,DWORD(maxCode-offset)))return false;
    auto at=std::strlen(url);
    if(at+fragmentChars+2>maxCode)return false;
    url[at++]='#';
    if(!base64Url(key.data(),unsigned(key.size()),url+at,DWORD(maxCode-at)))return false;
    std::memcpy(out,url,at+fragmentChars+1);
    return true;
}
bool parseLink(const char *in,const char *kind,void *value,DWORD &size){
    char aad[40]{};
    prefix(kind,aad);
    const auto offset=std::strlen(aad);
    if(!in || !value || std::strncmp(in,aad,offset))return false;
    const size_t n=strnlen_s(in,maxCode);
    if(n>=maxCode || n<=offset+fragmentChars+1)return false;
    const size_t split=n-fragmentChars-1;
    if(in[split]!='#')return false;
    Secret key{};
    Byte wire[maxEnvelopePlain+wrapOverhead]{},plain[maxEnvelopePlain]{};
    Wipe scrub{key.data(),key.size()},clean{wire,sizeof wire},erase{plain,sizeof plain};
    DWORD keySize=DWORD(key.size()),length=sizeof wire;
    if(!readUrl(in+split+1,fragmentChars,key.data(),keySize) || keySize!=key.size() ||
       !readUrl(in+offset,split-offset,wire,length) || length<=wrapOverhead ||
       length>sizeof wire || length-wrapOverhead>size ||
       !response(false,key,wire,plain,length-wrapOverhead,aad))return false;
    size=length-wrapOverhead;
    std::memcpy(value,plain,size);
    return true;
}
