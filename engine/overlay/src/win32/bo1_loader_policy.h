#pragma once
#include <windows.h>

namespace NexoImages {
inline bool harden() {
    // All private entry points and the game's Bink DLL use absolute paths.
    // Implicit requests for system libraries must not also search the game
    // folder, a user's PATH or directories registered by unrelated software.
    auto kernel=GetModuleHandleW(L"kernel32.dll");
    auto policy=reinterpret_cast<decltype(&SetProcessMitigationPolicy)>(
        GetProcAddress(kernel,"SetProcessMitigationPolicy"));
    if(policy){
        PROCESS_MITIGATION_EXTENSION_POINT_DISABLE_POLICY extensions{};
        extensions.DisableExtensionPoints=1;
        policy(ProcessExtensionPointDisablePolicy,&extensions,sizeof extensions);
        PROCESS_MITIGATION_IMAGE_LOAD_POLICY images{};
        images.NoRemoteImages=1;
        images.NoLowMandatoryLabelImages=1;
        images.PreferSystem32Images=1;
        if(!policy(ProcessImageLoadPolicy,&images,sizeof images)){
            // Earlier Windows releases may lack PreferSystem32Images.
            images.PreferSystem32Images=0;
            policy(ProcessImageLoadPolicy,&images,sizeof images);
        }
    }
    auto restrictSearch=reinterpret_cast<decltype(&SetDefaultDllDirectories)>(
        GetProcAddress(kernel,"SetDefaultDllDirectories"));
    return restrictSearch && restrictSearch(LOAD_LIBRARY_SEARCH_SYSTEM32);
}
}
