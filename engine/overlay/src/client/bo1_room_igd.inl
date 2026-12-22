// UPnP IGD discovery is restricted to the default router on this interface.
// No arbitrary LOCATION, DNS lookup, redirects, credentials or XML entities.
using Text=std::wstring;
Text address(uint32_t ip){
    wchar_t buf[INET_ADDRSTRLEN]{};
    return InetNtopW(AF_INET,&ip,buf,INET_ADDRSTRLEN)?buf:L"";
}
struct Http {
    HINTERNET h=nullptr;
    ~Http(){if(h)WinHttpCloseHandle(h);}
};
struct RouterUrl {
    INTERNET_PORT port=80;
    Text path;
    bool set(const Text &url,const Text &router){
        for(auto c:url)if(c<33 || c>126 || c==L'\\' || c==L'#')return false;
        if(url.empty() || url.size()>1024 || url.find(L"//")==0)return false;
        if(url[0]==L'/'){path=url;return true;}
        const Text prefix=L"http://"+router;
        if(url.compare(0,prefix.size(),prefix))return false;
        auto pos=prefix.size();
        unsigned value=80;
        if(url[pos]==L':'){
            value=0;
            while(++pos<url.size() && url[pos]>=L'0' && url[pos]<=L'9'){
                value=value*10+unsigned(url[pos]-L'0');
                if(value>65535)return false;
            }
        }
        if(!value || (pos<url.size() && (url[pos]!=L'/' || url[pos+1]==L'/')))return false;
        port=INTERNET_PORT(value);path=pos==url.size()?L"/":url.substr(pos);return true;
    }
    // Resolve a relative controlURL on the local gateway only. A URLBase
    // may change the port, never the numeric address or the scheme.
    bool control(const Text &endpoint,const Text &base,const Text &router){
        if(endpoint.empty() || router.empty())return false;
        RouterUrl resolved=*this;
        if(!base.empty() && (base.find(L"http://")!=0 || !resolved.set(base,router)))return false;
        Text target=endpoint;
        if(target.front()!=L'/' && target.find(L"http://")!=0){
            if(target.find(L':')!=Text::npos || target.front()==L'?')return false;
            const auto dir=resolved.path.substr(0,resolved.path.find(L'?'));
            target=dir.substr(0,dir.rfind(L'/')+1)+target;
        }
        if(!resolved.set(target,router))return false;
        const Text clean=resolved.path.substr(0,resolved.path.find(L'?'))+L"/";
        if(clean.find(L"/../")!=Text::npos || clean.find(L'%')!=Text::npos)return false;
        *this=resolved;
        return true;
    }
};
struct Fields {
    Text base,service,control,external,error,client,port,description,duration,enabled;
    bool parse(const std::string &body){
        if(body.empty() || body.size()>65536)return false;
        IStream *stream=SHCreateMemStream(reinterpret_cast<const Byte*>(body.data()),UINT(body.size()));
        if(!stream)return false;
        IXmlReader *reader=nullptr;
        if(FAILED(CreateXmlReader(__uuidof(IXmlReader),reinterpret_cast<void**>(&reader),nullptr))){
            stream->Release();return false;
        }
        bool ok=SUCCEEDED(reader->SetProperty(XmlReaderProperty_DtdProcessing,DtdProcessing_Prohibit)) &&
            SUCCEEDED(reader->SetProperty(XmlReaderProperty_MaxElementDepth,32)) &&
            SUCCEEDED(reader->SetInput(stream));
        Text type,url;
        Text *dst=nullptr;
        XmlNodeType node{};
        HRESULT result=S_OK;
        while(ok && (result=reader->Read(&node))==S_OK){
            const wchar_t *s=nullptr;
            if(node==XmlNodeType_DocumentType){ok=false;break;}
            if(node==XmlNodeType_Text || node==XmlNodeType_CDATA){
                if(dst){
                    if(FAILED(reader->GetValue(&s,nullptr)) || !s || std::wcslen(s)>1024){ok=false;break;}
                    dst->append(s);
                    if(dst->size()>1024)ok=false;
                }
                continue;
            }
            if(node!=XmlNodeType_Element && node!=XmlNodeType_EndElement)continue;
            if(dst && node==XmlNodeType_EndElement){
                const auto begin=dst->find_first_not_of(L" \r\n\t");
                if(begin==Text::npos)dst->clear();
                else *dst=dst->substr(begin,dst->find_last_not_of(L" \r\n\t")-begin+1);
            }
            dst=nullptr;
            if(FAILED(reader->GetLocalName(&s,nullptr)) || !s){ok=false;break;}
            const Text name(s);
            if(node==XmlNodeType_EndElement){
                if(name==L"service" && control.empty() && !url.empty() &&
                  (type==L"urn:schemas-upnp-org:service:WANIPConnection:1" ||
                   type==L"urn:schemas-upnp-org:service:WANIPConnection:2" ||
                   type==L"urn:schemas-upnp-org:service:WANPPPConnection:1")){
                    service=type;control=url;
                }
            }else if(name==L"service"){type.clear();url.clear();}
            else if(name==L"URLBase")dst=&base;
            else if(name==L"serviceType")dst=&type;
            else if(name==L"controlURL")dst=&url;
            else if(name==L"NewExternalIPAddress")dst=&external;
            else if(name==L"errorCode")dst=&error;
            else if(name==L"NewInternalClient")dst=&client;
            else if(name==L"NewInternalPort")dst=&port;
            else if(name==L"NewPortMappingDescription")dst=&description;
            else if(name==L"NewLeaseDuration")dst=&duration;
            else if(name==L"NewEnabled")dst=&enabled;
        }
        reader->Release();stream->Release();
        return ok && result==S_FALSE;
    }
};
struct Igd {
    Http session;
    Text router,service,tag,selector;
    RouterUrl url;
    DWORD call(Fields &fields,const Text &action=L"",const Text &args=L""){
        Http server{WinHttpConnect(session.h,router.c_str(),url.port,0)};
        if(!server.h)return 0;
        Http req{WinHttpOpenRequest(server.h,action.empty()?L"GET":L"POST",url.path.c_str(),
                                   nullptr,nullptr,nullptr,WINHTTP_FLAG_REFRESH)};
        if(!req.h)return 0;
        DWORD disable=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION;
        if(!WinHttpSetOption(req.h,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof disable))return 0;
        Text headers;
        std::string body;
        if(!action.empty()){
            headers=L"Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \""+service+L"#"+action+L"\"\r\n";
            const Text xml=L"<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                L"s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:"+action+
                L" xmlns:u=\""+service+L"\">"+args+L"</u:"+action+L"></s:Body></s:Envelope>";
            for(auto c:xml)body.push_back(char(c));
        }
        if(!WinHttpSendRequest(req.h,headers.c_str(),DWORD(headers.size()),body.data(),DWORD(body.size()),DWORD(body.size()),0) ||
           !WinHttpReceiveResponse(req.h,nullptr))return 0;
        DWORD status=0,size=sizeof status;
        if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&size,nullptr) ||
           (status!=200 && status!=500))return 0;
        std::string reply;
        const auto until=GetTickCount64()+900;
        for(;;){
            char data[4096];DWORD got=0;
            if(GetTickCount64()>until || !WinHttpReadData(req.h,data,sizeof data,&got) || reply.size()+got>65536)return 0;
            if(!got)break;
            reply.append(data,got);
        }
        return fields.parse(reply)?status:0;
    }
    bool discover(uint32_t gateway,const Text &location,const Request &r){
        router=address(gateway);
        if(router.empty() || !url.set(location,router) || location.find(L"http://")!=0)return false;
        session.h=WinHttpOpen(L"NEXO",WINHTTP_ACCESS_TYPE_NO_PROXY,nullptr,nullptr,0);
        if(!session.h || !WinHttpSetTimeouts(session.h,350,450,450,550))return false;
        Fields root;
        if(call(root)!=200 || !url.control(root.control,root.base,router))return false;
        service=root.service;
        tag=L"NEXO-";
        for(Byte b:r.nonce){
            tag+=L"0123456789abcdef"[b>>4];tag+=L"0123456789abcdef"[b&15];
        }
        selector=L"<NewRemoteHost></NewRemoteHost><NewExternalPort>"+std::to_wstring(r.local.port)+
                 L"</NewExternalPort><NewProtocol>UDP</NewProtocol>";
        return true;
    }
    bool owns(const Request &r,const Fields &entry)const{
        return entry.client==address(r.local.ip) && entry.port==std::to_wstring(r.local.port) && entry.description==tag;
    }
    bool publicIp(Request &r,uint32_t observed){
        Fields f;
        return call(f,L"GetExternalIPAddress")==200 && InetPtonW(AF_INET,f.external.c_str(),&r.external.ip)==1 &&
               internetAddress(r.external.ip) && (!observed || r.external.ip==observed);
    }
    bool update(Request &r,bool renew,HANDLE stop){
        Fields before;
        const auto status=call(before,L"GetSpecificPortMappingEntry",selector);
        if(renew ? status!=200 || !owns(r,before) : status!=500 || before.error!=L"714")return false;
        if(WaitForSingleObject(stop,0)!=WAIT_TIMEOUT)return false;
        Fields result;
        const auto args=selector+L"<NewInternalPort>"+std::to_wstring(r.local.port)+L"</NewInternalPort><NewInternalClient>"+
            address(r.local.ip)+L"</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>"+tag+
            L"</NewPortMappingDescription><NewLeaseDuration>"+std::to_wstring(leaseSeconds)+L"</NewLeaseDuration>";
        // Even on a lost SOAP response check ownership. Never retry with a
        // zero lease (725 = permanent mappings only).
        call(result,L"AddPortMapping",args);
        Fields after;
        if(call(after,L"GetSpecificPortMappingEntry",selector)!=200 || !owns(r,after))return false;
        r.external.port=r.local.port;
        r.duration=0;
        if((after.enabled==L"1" || after.enabled==L"true") && after.duration.size()<=3 &&
            after.duration.find_first_not_of(L"0123456789")==Text::npos)
            r.duration=unsigned(std::wcstoul(after.duration.c_str(),nullptr,10));
        return true;
    }
    void remove(const Request &r){
        Fields entry,result;
        if(call(entry,L"GetSpecificPortMappingEntry",selector)==200 && owns(r,entry))
            call(result,L"DeletePortMapping",selector);
    }
};
