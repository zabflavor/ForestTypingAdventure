#pragma once

#include <windows.h>
#include <sapi.h>
#include <wrl/client.h>
#include <cwchar>

#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "Sapi.lib")

// SAPI 的 Language 属性由分号分隔，保存十六进制语言 ID。
inline bool isEnglishVoice(ISpObjectToken* token) {
    Microsoft::WRL::ComPtr<ISpDataKey> attributes;
    wchar_t* languages = nullptr;
    if (FAILED(token->OpenKey(L"Attributes", attributes.GetAddressOf())) ||
        FAILED(attributes->GetStringValue(L"Language", &languages))) {
        return false;
    }
    bool english = false;
    const wchar_t* entry = languages;
    while ((*entry != L'\0') && !english) {
        wchar_t* end = nullptr;
        const unsigned long language = std::wcstoul(entry, &end, 16);
        english = (end != entry) && (PRIMARYLANGID(language) == LANG_ENGLISH);
        const wchar_t* separator = std::wcschr(entry, L';');
        if (separator == nullptr) {
            break;
        }
        entry = separator + 1;
    }
    CoTaskMemFree(languages);
    return english;
}

class EnglishSpeech {
public:
    EnglishSpeech() = default;
    EnglishSpeech(const EnglishSpeech&) = delete;
    EnglishSpeech& operator=(const EnglishSpeech&) = delete;

    bool open() {
        if (voice_) {
            return true;
        }
        if (!comInitialized_) {
            const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (FAILED(initialized) && (initialized != RPC_E_CHANGED_MODE)) {
                return false;
            }
            comInitialized_ = SUCCEEDED(initialized);
        }
        Microsoft::WRL::ComPtr<ISpVoice> candidate;
        Microsoft::WRL::ComPtr<ISpObjectTokenCategory> category;
        Microsoft::WRL::ComPtr<IEnumSpObjectTokens> voices;
        if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(candidate.GetAddressOf()))) ||
            FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(category.GetAddressOf()))) ||
            FAILED(category->SetId(SPCAT_VOICES, FALSE)) ||
            FAILED(category->EnumTokens(nullptr, nullptr, voices.GetAddressOf()))) {
            return false;
        }
        Microsoft::WRL::ComPtr<ISpObjectToken> token;
        ULONG count = 0;
        while (voices->Next(1, token.ReleaseAndGetAddressOf(), &count) == S_OK) {
            if (isEnglishVoice(token.Get()) && SUCCEEDED(candidate->SetVoice(token.Get()))) {
                voice_.Swap(candidate);
                return true;
            }
        }
        return false;
    }

    bool speak(const wchar_t* word) {
        return voice_ && SUCCEEDED(voice_->Speak(word, SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, nullptr));
    }

    HRESULT status() const {
        const HRESULT done = voice_->WaitUntilDone(0);
        if (done != S_OK) {
            return done;
        }
        SPVOICESTATUS state{};
        const HRESULT result = voice_->GetStatus(&state, nullptr);
        return FAILED(result) ? result : state.hrLastResult;
    }

    void stop() {
        if (voice_) {
            voice_->Speak(nullptr, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
        }
    }

    ~EnglishSpeech() {
        stop();
        voice_.Reset();
        if (comInitialized_) {
            CoUninitialize();
        }
    }

private:
    Microsoft::WRL::ComPtr<ISpVoice> voice_;
    bool comInitialized_ = false;
};
