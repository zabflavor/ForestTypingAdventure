#pragma once

#include <windows.h>
#include <sapi.h>
#include <wrl/client.h>
#include <cwchar>

#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "Sapi.lib")

class EnglishSpeech {
public:
    EnglishSpeech() = default;
    EnglishSpeech(const EnglishSpeech&) = delete;
    EnglishSpeech& operator=(const EnglishSpeech&) = delete;

    bool open() {
        if (voice) {
            return true;
        }
        // 只有本对象成功初始化 COM，析构时才需要配对清理。
        if (!mustUninitializeCom) {
            const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (SUCCEEDED(initialized)) {
                mustUninitializeCom = true;
            }
            else if (initialized != RPC_E_CHANGED_MODE) {
                return false;
            }
            // 如果线程已使用另一种 COM 模式，继续尝试朗读，无需本对象清理。
        }

        // 创建朗读器，找到支持英语的声音后才保存它。
        Microsoft::WRL::ComPtr<ISpVoice> reader;
        HRESULT result = CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_INPROC_SERVER,
                                          IID_PPV_ARGS(reader.GetAddressOf()));
        if (FAILED(result)) {
            return false;
        }

        // 获取电脑上安装的语音列表。
        Microsoft::WRL::ComPtr<ISpObjectTokenCategory> category;
        result = CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(category.GetAddressOf()));
        if (FAILED(result)) {
            return false;
        }
        result = category->SetId(SPCAT_VOICES, FALSE);
        if (FAILED(result)) {
            return false;
        }

        Microsoft::WRL::ComPtr<IEnumSpObjectTokens> voices;
        result = category->EnumTokens(nullptr, nullptr, voices.GetAddressOf());
        if (FAILED(result)) {
            return false;
        }

        // 每次取一个声音。如果设置失败，继续试下一个。
        Microsoft::WRL::ComPtr<ISpObjectToken> token;
        ULONG count = 0;
        while (true) {
            // 先释放上一个声音的引用，再接收下一个声音。
            token.Reset();
            result = voices->Next(1, token.GetAddressOf(), &count);
            if (result != S_OK) {
                break;
            }
            if (!isEnglishVoice(token.Get())) {
                continue;
            }

            result = reader->SetVoice(token.Get());
            if (SUCCEEDED(result)) {
                voice.Swap(reader);
                return true;
            }
        }
        return false;
    }

    bool speak(const wchar_t* word) {
        if (!voice) {
            return false;
        }
        // 清除上一次朗读，异步朗读纯文本，让游戏继续刷新。
        const DWORD flags = (SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML);
        const HRESULT result = voice->Speak(word, flags, nullptr);
        return SUCCEEDED(result);
    }

    HRESULT status() const {
        // 等待时间为 0，只查询当前进度。
        const HRESULT done = voice->WaitUntilDone(0);
        if (done != S_OK) {
            return done;
        }
        SPVOICESTATUS state{};
        const HRESULT result = voice->GetStatus(&state, nullptr);
        if (FAILED(result)) {
            return result;
        }
        return state.hrLastResult;
    }

    void stop() {
        if (voice) {
            voice->Speak(nullptr, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
        }
    }

    ~EnglishSpeech() {
        stop();
        voice.Reset();
        if (mustUninitializeCom) {
            CoUninitialize();
        }
    }

private:
    // Language 里可以有多个十六进制语言编号，例如 804;409。
    static bool isEnglishVoice(ISpObjectToken* token) {
        Microsoft::WRL::ComPtr<ISpDataKey> attributes;
        // Attributes 是 Windows 用来存放语音属性的子项名。
        HRESULT result = token->OpenKey(L"Attributes", attributes.GetAddressOf());
        if (FAILED(result)) {
            return false;
        }

        wchar_t* languages = nullptr;
        // Language 是属性中保存语言编号的字段名。
        result = attributes->GetStringValue(L"Language", &languages);
        if (FAILED(result)) {
            return false;
        }

        bool english = false;
        const wchar_t* entry = languages;
        while (*entry != L'\0') {
            wchar_t* end = nullptr;
            const unsigned long language = std::wcstoul(entry, &end, 16);
            const bool hasNumber = (end != entry);
            const bool isEnglish = (PRIMARYLANGID(language) == LANG_ENGLISH);
            if (hasNumber && isEnglish) {
                english = true;
                break;
            }

            const wchar_t* separator = std::wcschr(entry, L';');
            if (separator == nullptr) {
                break;
            }
            entry = separator + 1;
        }
        // 即使提前找到英语，也要释放 Windows 分配的字符串。
        CoTaskMemFree(languages);
        return english;
    }

    Microsoft::WRL::ComPtr<ISpVoice> voice;
    bool mustUninitializeCom = false;
};
