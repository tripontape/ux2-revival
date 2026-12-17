#include <optional>
#include "UX2Asio.hpp"
#include "BufferSettings.hpp"
#include "Stream.hpp"
#include "Shared.hpp"
#include "Meters.hpp"

#include <avrt.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <new>
#include <thread>
#include <vector>

namespace {

using namespace ux2;

std::atomic<long> objects{0};
std::atomic<long> locks{0};

struct ModuleObject {
    ModuleObject() { ++objects; }
    ~ModuleObject() { --objects; }
};

template<typename T> void split64(T& value, uint64_t number)
{
    value.hi = static_cast<unsigned long>(number >> 32);
    value.lo = static_cast<unsigned long>(number);
}

uint64_t clockNs()
{
    static const uint64_t frequency = [] {
        LARGE_INTEGER value{};
        QueryPerformanceFrequency(&value);
        return static_cast<uint64_t>(value.QuadPart);
    }();
    LARGE_INTEGER ticks{};
    QueryPerformanceCounter(&ticks);
    const auto value = static_cast<uint64_t>(ticks.QuadPart);
    return (value / frequency) * 1000000000 + (value % frequency) * 1000000000 / frequency;
}

class Driver final : public IASIO, private ModuleObject {
    using Block = std::array<std::vector<int32_t>, 2>;
    using Channel = std::array<std::vector<int32_t>, 2>;

    std::atomic<ULONG> references_{1};
    std::mutex errorMutex_;
    char error_[124]{};
    bool initialized_ = false;
    bool prepared_ = false;
    bool timeInfo_ = false;
    bool overloadMessage_ = false;
    DWORD rate_ = 48000;
    Settings settings_=load();
    HWND hostWindow_ = nullptr;
    ASIOCallbacks callbacks_{};
    std::array<Channel, 4> inputs_, outputs_;
    Event quit_{true}, started_{true};
    std::thread thread_;
    std::atomic<bool> startOk_{false};
    std::atomic<unsigned> positionVersion_{0};
    std::atomic<uint64_t> samples_{0}, timeNs_{0};

    long frames()const{return settings_.block;}
    static void copyText(char* output, const char* text, size_t size)
    {
        if (output) std::snprintf(output, size, "%s", text);
    }

    void logError(const char* operation, HRESULT result)
    {
        std::lock_guard lock(errorMutex_);
        std::snprintf(error_, sizeof(error_), "%s (0x%08lX)", operation,
            static_cast<unsigned long>(result));
        SYSTEMTIME t{};GetLocalTime(&t);
        char report[256]{};
        std::snprintf(report,sizeof report,"%04u-%02u-%02u %02u:%02u:%02u  %lu Hz / %lu  %s",
          unsigned(t.wYear),unsigned(t.wMonth),unsigned(t.wDay),unsigned(t.wHour),unsigned(t.wMinute),unsigned(t.wSecond),rate_,settings_.block,error_);
        RegSetKeyValueA(HKEY_CURRENT_USER,"Software\\UX2 Revival","LastAsioError",REG_SZ,report,DWORD(std::strlen(report)+1));
    }

    void position(uint64_t samples, uint64_t time)
    {
        ++positionVersion_;
        samples_.store(samples);
        timeNs_.store(time);
        ++positionVersion_;
    }

    void pump()
    {
        std::optional<Stream> transport;
        DWORD task=0;
        struct Priority{HANDLE h;~Priority(){if(h)AvRevertMmThreadCharacteristics(h);}} priority{AvSetMmThreadCharacteristicsW(L"Pro Audio",&task)};
        unsigned pos=0;long index=0;
        uint64_t sample=0;
        std::array<std::array<int,2>,2048> delayed{};
        auto transfer=[&](int* src,int* dst,unsigned n,int* shared){
          for(unsigned i=0;i<n;++i){
            for(int c=0;c<2;++c){
              auto& input=inputs_[c][index];
              int v=src[i*2+settings_.input(c)];
              if(!input.empty()){
                if(settings_.depth==32)input[pos]=v;
                else std::memcpy((char*)input.data()+pos*2,(char*)&v+2,2);
              }
              int from=shared?c:settings_.out(c);
              int playback=from<0?0:delayed[pos][from];
              if(!shared&&from>=0&&settings_.monitor){
               int64_t mix=int64_t(playback)+src[2*i+settings_.input(from)]/(1<<(4-settings_.monitor));
               playback=int(std::clamp<int64_t>(mix,INT32_MIN,INT32_MAX));
              }
              dst[2*i+c]=playback;
              if(shared)playback=shared[c];
              auto& send=inputs_[c+2][index];
              if(!send.empty()){
               if(settings_.depth==32)send[pos]=playback&~255;
               else std::memcpy((char*)send.data()+pos*2,(char*)&playback+2,2);
              }
            }
            if(++pos<settings_.block)continue;
            pos=0;
            if(!startOk_.exchange(true))SetEvent(started_.get());
            const auto time = clockNs();
            position(sample, time);
            if (timeInfo_) {
                ASIOTime timing{};
                timing.timeInfo.speed = 1.0;
                timing.timeInfo.sampleRate = rate_;
                timing.timeInfo.flags = kSystemTimeValid | kSamplePositionValid | kSampleRateValid;
                split64(timing.timeInfo.systemTime, time);
                split64(timing.timeInfo.samplePosition, sample);
                callbacks_.bufferSwitchTimeInfo(&timing, index, ASIOTrue);
            } else {
                callbacks_.bufferSwitch(index, ASIOTrue);
            }


            for(int c=0;c<2;++c){
              auto& out=outputs_[c][index];
              for(unsigned j=0;j<settings_.block;j++){
                if(out.empty())delayed[j][c]=0;
                else if(settings_.depth==32)delayed[j][c]=out[j];
                else std::memcpy((char*)&delayed[j][c]+2,(char*)out.data()+2*j,2);
              }
            }
            sample+=settings_.block;index^=1;
          }
        };
        Link link;
        if(link.connect(false)&&link.bus->server){
          link.run(quit_.get(),rate_,settings_,transfer);
          return;
        }
        for(unsigned retry=0;;retry++){
         try{transport.emplace().start(rate_,settings_.queue,settings_.code(),settings_.depth==32);break;}
         catch(AudioFailure e){
          transport.reset();
          if(retry==7||e.code==E_INVALIDARG)throw;
          if(WaitForSingleObject(quit_.get(),160)==0)throw;
         }
        }
        auto& stream=*transport;
        Meters meters(stream.u,settings_.source);
        stream.run(quit_.get(),[&](int* src,int* dst,unsigned n){
          transfer(src,dst,n,nullptr);
          meters.observe(src,dst,n,settings_);
        });
    }

    void run()
    {
        try {
            ComScope com;
            pump();
        } catch (const AudioFailure& failure) {
            logError(failure.operation, failure.code);
        } catch (...) {
            logError("Audio worker failed", E_FAIL);
        }
        SetEvent(started_.get());
        if (startOk_.load() && WaitForSingleObject(quit_.get(), 0) != WAIT_OBJECT_0 &&
            callbacks_.asioMessage &&
            callbacks_.asioMessage(kAsioSelectorSupported, kAsioResetRequest, nullptr, nullptr)) {
            callbacks_.asioMessage(kAsioResetRequest, 0, nullptr, nullptr);
        }
    }

public:
    ~Driver() { stop(); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** value) override
    {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (id != IID_IUnknown && id != UX2Class) return E_NOINTERFACE;
        *value = static_cast<IASIO*>(this);
        AddRef();
        return S_OK;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG remaining = --references_;
        if (!remaining) delete this;
        return remaining;
    }

    ASIOBool init(void* window) override
    {
        if (initialized_) return ASIOTrue;
        hostWindow_ = static_cast<HWND>(window);
        try {
            ComScope com(true);
            // Enumerate without reserving the USB stream during ASIO discovery.
            // A scan can precede USB enumeration. Only start() claims and validates the hardware.
            if (!quit_.get() || !started_.get()) throw AudioFailure{E_FAIL, "Create worker events"};
            initialized_ = true;
            return ASIOTrue;
        } catch (const AudioFailure& failure) {
            logError(failure.operation, failure.code);
            return ASIOFalse;
        }
    }

    void getDriverName(char* name) override { copyText(name, UX2Name, 32); }
    long getDriverVersion() override { return 7; }
    void getErrorMessage(char* message) override
    {
        std::lock_guard lock(errorMutex_);
        copyText(message, error_, 124);
    }

    ASIOError start() override
    {
        if (!prepared_ || thread_.joinable()) return ASE_InvalidMode;
        {std::lock_guard lock(errorMutex_);error_[0]=0;}
        ResetEvent(quit_.get());
        ResetEvent(started_.get());
        startOk_.store(false);
        position(0, 0);
        try {
            thread_ = std::thread(&Driver::run, this);
        } catch (...) {
            logError("Start audio worker", E_FAIL);
            return ASE_HWMalfunction;
        }
        if (WaitForSingleObject(started_.get(), 10000) != WAIT_OBJECT_0 || !startOk_.load()) {
            stop();
            return ASE_HWMalfunction;
        }
        return ASE_OK;
    }

    ASIOError stop() override
    {
        if (!thread_.joinable()) return ASE_OK;
        if (thread_.get_id() == std::this_thread::get_id()) return ASE_InvalidMode;
        SetEvent(quit_.get());
        thread_.join();
        return ASE_OK;
    }

    ASIOError getChannels(long* in, long* out) override
    {
        if (!in || !out) return ASE_InvalidParameter;
        *in=4; *out=2;
        return ASE_OK;
    }

    ASIOError getLatencies(long* in, long* out) override
    {
        if (!in || !out) return ASE_InvalidParameter;
        *in = frames();
        Handle shared{OpenFileMappingW(FILE_MAP_READ,FALSE,L"Local\\UX2Revival.Audio.4")};
        *out = (shared.value?long(std::max<DWORD>(768,settings_.block)):0)+long(settings_.queue * rate_ / 1000)+int(rate_ / 200);
        return ASE_OK;
    }

    ASIOError getBufferSize(long* minimum, long* maximum, long* preferred, long* granularity) override
    {
        if (!minimum || !maximum || !preferred || !granularity) return ASE_InvalidParameter;
        *minimum=64; *maximum=2048; *preferred=frames();
        *granularity = -1;
        return ASE_OK;
    }

    ASIOError canSampleRate(ASIOSampleRate rate) override
    {
        return rate == 44100 || rate == 48000 ? ASE_OK : ASE_NoClock;
    }
    ASIOError getSampleRate(ASIOSampleRate* rate) override
    {
        if (!rate) return ASE_InvalidParameter;
        *rate = rate_;
        return ASE_OK;
    }
    ASIOError setSampleRate(ASIOSampleRate rate) override
    {
        if (canSampleRate(rate) != ASE_OK) return ASE_NoClock;
        if (prepared_ && rate != rate_) return ASE_InvalidMode;
        rate_ = static_cast<DWORD>(rate);
        return ASE_OK;
    }

    ASIOError getClockSources(ASIOClockSource* clock, long* count) override
    {
        if (!clock || !count || *count < 1) return ASE_InvalidParameter;
        *count = 1;
        *clock = {};
        clock->associatedChannel = clock->associatedGroup = -1;
        clock->isCurrentSource = ASIOTrue;
        copyText(clock->name, "UX2 internal", sizeof(clock->name));
        return ASE_OK;
    }
    ASIOError setClockSource(long source) override { return source == 0 ? ASE_OK : ASE_NotPresent; }

    ASIOError getSamplePosition(ASIOSamples* sample, ASIOTimeStamp* timestamp) override
    {
        if (!sample || !timestamp) return ASE_InvalidParameter;
        unsigned version;
        uint64_t value, time;
        do {
            version = positionVersion_.load();
            value = samples_.load();
            time = timeNs_.load();
        } while ((version & 1u) || version != positionVersion_.load());
        split64(*sample, value);
        split64(*timestamp, time);
        return ASE_OK;
    }

    ASIOError getChannelInfo(ASIOChannelInfo* info) override
    {
        if (!info || info->channel < 0 || info->channel >= (info->isInput?4:2)) return ASE_InvalidParameter;
        const auto& channels = info->isInput ? inputs_ : outputs_;
        info->isActive = channels[info->channel][0].empty() ? ASIOFalse : ASIOTrue;
        info->channelGroup = info->channel>=2?2:info->isInput && (settings_.source==3||settings_.source==7||settings_.source==9)?info->channel:0;
        info->type = settings_.depth==32?ASIOSTInt32LSB:ASIOSTInt16LSB;
        copyText(info->name, info->channel==2?"Playback L":info->channel==3?"Playback R":info->channel == 0 ? "UX2 L" : "UX2 R", sizeof(info->name));
        return ASE_OK;
    }

    ASIOError createBuffers(ASIOBufferInfo* info, long count, long size, ASIOCallbacks* callbacks) override
    {
        if (!initialized_ || prepared_) return ASE_InvalidMode;
        if (!info || count < 1 || count > 6 || size<64 || size>2048 || (size&(size-1)) || !callbacks ||
            (!callbacks->bufferSwitch && !callbacks->bufferSwitchTimeInfo)){
            logError("ASIO buffers or callbacks invalid",E_INVALIDARG);return ASE_InvalidParameter;
        }
        settings_.block=DWORD(size);
        bool seen[2][4]{};
        for (long channel = 0; channel < count; ++channel) {
            const auto index = info[channel].channelNum;
            const auto flow = info[channel].isInput != 0;
            if (index < 0 || index >= (flow?4:2) || seen[flow][index]) return ASE_InvalidParameter;
            seen[flow][index] = true;
        }
        try {
            for (long channel = 0; channel < count; ++channel) {
                auto& slots = info[channel].isInput ? inputs_ : outputs_;
                auto& buffer = slots[info[channel].channelNum];
                for (auto& part : buffer) part.assign(size, 0);
            }
        } catch (...) {
            disposeBuffers();
            return ASE_NoMemory;
        }
        for (long channel = 0; channel < count; ++channel) {
            auto& slots = info[channel].isInput ? inputs_ : outputs_;
            auto& buffer = slots[info[channel].channelNum];
            for (long index = 0; index < 2; ++index)
                info[channel].buffers[index] = buffer[index].data();
        }
        callbacks_ = *callbacks;
        timeInfo_ = callbacks_.bufferSwitchTimeInfo && (!callbacks_.bufferSwitch || (callbacks_.asioMessage &&
            callbacks_.asioMessage(kAsioSupportsTimeInfo, 0, nullptr, nullptr)));
        overloadMessage_ = callbacks_.asioMessage &&
            callbacks_.asioMessage(kAsioSelectorSupported, kAsioOverload, nullptr, nullptr);
        prepared_ = true;
        return ASE_OK;
    }

    ASIOError disposeBuffers() override
    {
        const ASIOError result = stop();
        if (result != ASE_OK) return result;
        for (auto& channel : inputs_) channel = {};
        for (auto& channel : outputs_) channel = {};
        callbacks_ = {};
        prepared_ = false;
        settings_=load();
        return ASE_OK;
    }

    ASIOError controlPanel() override
    {
        Settings selected=load();
        if(panel(hostWindow_,selected,thread_.joinable())==-1)return ASE_HWMalfunction;
        if(selected==settings_)return ASE_OK;
        if(!prepared_){
            settings_=selected;
        } else if (callbacks_.asioMessage &&
            callbacks_.asioMessage(kAsioSelectorSupported, kAsioResetRequest, nullptr, nullptr)) {
            // Hosts must dispose and recreate their buffers when the ASIO block length changes.
            callbacks_.asioMessage(kAsioResetRequest, 0, nullptr, nullptr);
        }
        return ASE_OK;
    }
    ASIOError future(long selector, void*) override
    {
        return selector == kAsioCanTimeInfo ? ASE_SUCCESS : ASE_NotPresent;
    }
    ASIOError outputReady() override { return ASE_NotPresent; }
};

class Factory final : public IClassFactory, private ModuleObject {
    std::atomic<ULONG> references_{1};
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** value) override
    {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (id != IID_IUnknown && id != IID_IClassFactory) return E_NOINTERFACE;
        *value = static_cast<IClassFactory*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG count = --references_;
        if (!count) delete this;
        return count;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID id, void** value) override
    {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        auto* driver = new (std::nothrow) Driver;
        if (!driver) return E_OUTOFMEMORY;
        const HRESULT result = driver->QueryInterface(id, value);
        driver->Release();
        return result;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override
    {
        if (lock) ++locks;
        else --locks;
        return S_OK;
    }
};

} // namespace

extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID id, REFIID type, void** value)
{
    if (!value) return E_POINTER;
    *value = nullptr;
    if (id != UX2Class) return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory = new (std::nothrow) Factory;
    if (!factory) return E_OUTOFMEMORY;
    const HRESULT result = factory->QueryInterface(type, value);
    factory->Release();
    return result;
}

extern "C" HRESULT WINAPI DllCanUnloadNow()
{
    return objects.load() == 0 && locks.load() == 0 ? S_OK : S_FALSE;
}
