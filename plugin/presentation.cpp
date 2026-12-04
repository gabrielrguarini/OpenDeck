#include <FFGLSDK.h>
#include <windows.h>
#include "../include/opendeck-session.h"
#include "../include/opendeck-thumbnail-http.h"
#include "../include/opendeck-thumbnail-refresh.h"
#include <filesystem>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <thread>

void* openReceiver(const char*);
bool bindFrame(void*);
void unbindFrame(void*);
void closeReceiver(void*);
extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace {
enum Parameter { File, Previous, Next, Play, Stop, Page, Go, SizeMode, Zoom, ThumbnailPort, PageSeek };
std::atomic<unsigned long> serial{0};
std::atomic<int> sizeMode{1}, zoomPermille{1000};
const char* vertex = R"(#version 410 core
layout(location=0) in vec4 p; layout(location=1) in vec2 t;
out vec2 uv; void main(){gl_Position=p; uv=vec2(t.x,1.-t.y);})";
const char* fragment = R"(#version 410 core
uniform sampler2D frame; uniform vec2 outputSize; uniform float sizeMode; uniform float zoom; uniform float scrollPosition; uniform float scrollEnabled; uniform float loaded; uniform float seconds; in vec2 uv; out vec4 color;
void main(){
    if(loaded<0.5){
        vec2 p=uv-vec2(0.5); float radius=length(p);
        float angle=mod(atan(p.y,p.x)-seconds*2.0+6.2831853,6.2831853);
        float ring=1.0-smoothstep(0.009,0.02,abs(radius-0.095));
        float arc=1.0-smoothstep(0.35,1.25,angle);
        float centerGlow=1.0-smoothstep(0.012,0.023,radius);
        float glow=clamp(ring*arc+centerGlow,0.0,1.0);
        vec3 base=mix(vec3(0.055,0.085,0.13),vec3(0.09,0.15,0.22),uv.y);
        color=vec4(mix(base,vec3(0.25,0.68,0.96),glow),1.0);
        return;
    }
    vec2 size=vec2(textureSize(frame,0));
    float ratio=(outputSize.x/outputSize.y)*size.y/size.x;
    vec2 extent;
    if(sizeMode<.5) extent=size/outputSize;
    else if(sizeMode<1.5) extent=vec2(min(1.,1./ratio),min(1.,ratio));
    else extent=vec2(max(1.,1./ratio),max(1.,ratio));
    extent*=zoom;
    vec2 sourceUv=(uv-.5)/extent+.5;
    float scrollRange=max(0.,1.-1./extent.y);
    sourceUv.y+=scrollEnabled*(scrollPosition-scrollRange*.5);
    color=any(lessThan(sourceUv,vec2(0)))||any(greaterThan(sourceUv,vec2(1)))?vec4(0):texture(frame,sourceUv);
})";

struct Session {
    HANDLE stop{},prev{},next{},go{},pageMap{},process{},job{};
    OpenDeckSessionState* state{};
    std::wstring name;
    ~Session() {
        if (stop) SetEvent(stop);
        if (process && WaitForSingleObject(process,15000)==WAIT_TIMEOUT) {
            if (job) TerminateJobObject(job,ERROR_OPERATION_ABORTED);
            else TerminateProcess(process,ERROR_OPERATION_ABORTED);
            WaitForSingleObject(process,5000);
        }
        if (job) {
            if (WaitForSingleObject(job,0)==WAIT_TIMEOUT) {
                TerminateJobObject(job,ERROR_OPERATION_ABORTED);
                WaitForSingleObject(job,5000);
            }
            CloseHandle(job);
        }
        if (process) CloseHandle(process);
        if (state) UnmapViewOfFile(state);
        for (auto h : {stop,prev,next,go,pageMap}) if (h) CloseHandle(h);
    }
    bool start(const std::filesystem::path& path) {
        if (!path.is_absolute() || path.native().find(L'"') != std::wstring::npos) return false;
        wchar_t dll[32768]{};
        if (!GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase),dll,32768)) return false;
        auto dir=std::filesystem::path(dll).parent_path();
        name=L"Presentation-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(++serial);
        stop=CreateEventW(nullptr,TRUE,FALSE,(name+L"-stop").c_str());
        prev=CreateEventW(nullptr,FALSE,FALSE,(name+L"-prev").c_str());
        next=CreateEventW(nullptr,FALSE,FALSE,(name+L"-next").c_str());
        go=CreateEventW(nullptr,FALSE,FALSE,(name+L"-go").c_str());
        pageMap=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(OpenDeckSessionState),(name+L"-page").c_str());
        state=static_cast<OpenDeckSessionState*>(MapViewOfFile(pageMap,FILE_MAP_WRITE,0,0,sizeof(OpenDeckSessionState)));
        if (!stop || !prev || !next || !go || !state) return false;
        InterlockedExchange(&state->currentPage,0);
        InterlockedExchange(&state->pageCount,0);
        InterlockedExchange(&state->outputWidth,1920);
        InterlockedExchange(&state->outputHeight,1080);
        InterlockedExchange(&state->sizeMode,1);
        InterlockedExchange(&state->zoomPermille,1000);
        std::filesystem::path exe;
        std::wstring args;
        if (!_wcsicmp(path.extension().c_str(),L".pdf")) {
            exe=dir/L"spout-source-v3.exe";
            args=L" --pdf "+name+L" \""+path.wstring()+L"\"";
        } else if (!_wcsicmp(path.extension().c_str(),L".pptx")) {
            wchar_t system[MAX_PATH]{};
            GetSystemDirectoryW(system,MAX_PATH);
            exe=std::filesystem::path(system)/L"WindowsPowerShell/v1.0/powershell.exe";
            args=L" -NoProfile -NonInteractive -STA -ExecutionPolicy Bypass -File \""+
                (dir/L"probe-powerpoint.ps1").wstring()+L"\" -Arena -ControlId "+name+
                L" -Presentation \""+path.wstring()+L"\"";
        } else return false;
        auto cmd=L"\""+exe.wstring()+L"\""+args;
        job=CreateJobObjectW(nullptr,nullptr);
        if (job) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
            limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if (!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))) {
                CloseHandle(job);
                job=nullptr;
            }
        }
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,nullptr,&si,&pi)) {
            if (job) { CloseHandle(job); job=nullptr; }
            return false;
        }
        if (job && !AssignProcessToJobObject(job,pi.hProcess)) {
            CloseHandle(job);
            job=nullptr;
        }
        if (ResumeThread(pi.hThread)==DWORD(-1)) {
            if (job) TerminateJobObject(job,ERROR_OPERATION_ABORTED);
            else TerminateProcess(pi.hProcess,ERROR_OPERATION_ABORTED);
            WaitForSingleObject(pi.hProcess,5000);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            if (job) { WaitForSingleObject(job,5000); CloseHandle(job); job=nullptr; }
            return false;
        }
        CloseHandle(pi.hThread);
        process=pi.hProcess;
        return true;
    }
    bool finished() const { return process && WaitForSingleObject(process,0)==WAIT_OBJECT_0; }
};

class Presentation : public CFFGLPlugin {
    std::mutex mutex;
    std::condition_variable wake;
    std::thread worker;
    std::string file, sender, connected;
    std::string page="1";
    std::string zoomDisplay="1.0x";
    char pageSeekDisplay[32]="0 / 0";
    std::string thumbnailPortText="8080";
    std::atomic<std::uint16_t> thumbnailPort{8080};
    bool closing=false, playing=false;
    bool thumbnailUpdatePending=false;
    unsigned thumbnailUpdateGeneration{};
    std::uint16_t thumbnailUpdatePort{8080};
    std::uint64_t thumbnailRevision{};
    opendeck::ThumbnailRefreshGate thumbnailRefresh;
    std::atomic<bool> pdfFile{false};
    std::atomic<int> seekPage{0}, seekPageCount{0};
    unsigned generation=0;
    HANDLE previousEvent{},nextEvent{};
    Session* active{};
    void* receiver{};
    ffglex::FFGLShader shader;
    ffglex::FFGLScreenQuad quad;

    void run() {
        std::unique_lock lock(mutex);
        unsigned seen=0;
        std::unique_ptr<Session> current;
        for (;;) {
            wake.wait_for(lock,std::chrono::milliseconds(100),[&]{return closing || seen!=generation || thumbnailUpdatePending;});
            if (closing) return;
            if (thumbnailUpdatePending) {
                const auto requestGeneration=thumbnailUpdateGeneration;
                const auto requestPort=thumbnailUpdatePort;
                thumbnailUpdatePending=false;
                lock.unlock();
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                lock.lock();
                if (closing) return;
                if (requestGeneration!=generation) continue;
                lock.unlock();
                opendeck::refreshSelectedClipThumbnail(requestPort);
                lock.lock();
                continue;
            }
            if (seen==generation) {
                if (current && current->finished()) {
                    previousEvent=nextEvent=nullptr;
                    active=nullptr;
                    sender.clear();
                    lock.unlock();
                    current.reset();
                    lock.lock();
                }
                continue;
            }
            previousEvent=nextEvent=nullptr;
            active=nullptr;
            sender.clear();
            seen=generation;
            auto path=file;
            bool launch=playing && !closing;
            lock.unlock();
            current.reset();
            if (launch) {
                try {
                    current=std::make_unique<Session>();
                    if (!current->start(std::filesystem::u8path(path))) current.reset();
                } catch (...) { current.reset(); }
            }
            lock.lock();
            if (closing) return;
            if (current && seen==generation) {
                active=current.get();
                seekPage.store(0);
                seekPageCount.store(0);
                InterlockedExchange(&active->state->sizeMode,sizeMode.load());
                InterlockedExchange(&active->state->zoomPermille,zoomPermille.load());
                sender.reserve(current->name.size());
                for (wchar_t ch : current->name) sender.push_back(static_cast<char>(ch));
                previousEvent=current->prev;
                nextEvent=current->next;
            }
        }
    }
public:
    Presentation() {
        SetMinInputs(0); SetMaxInputs(0);
        SetFileParamInfo(File,"File",{"pptx","pdf"},"");
        SetParamInfo(Previous,"Page -",FF_TYPE_EVENT,false);
        SetParamInfo(Next,"Page +",FF_TYPE_EVENT,false);
        SetParamInfo(Play,"Play",FF_TYPE_EVENT,false);
        SetParamInfo(Stop,"Stop",FF_TYPE_EVENT,false);
        SetParamInfo(Page,"Page / Slide",FF_TYPE_TEXT,"1");
        SetParamInfo(Go,"Go",FF_TYPE_EVENT,false);
        SetOptionParamInfo(SizeMode,"Size Mode",3,1.0f);
        SetParamElementInfo(SizeMode,0,"Native",0.0f);
        SetParamElementInfo(SizeMode,1,"Fit",1.0f);
        SetParamElementInfo(SizeMode,2,"Fill",2.0f);
        SetParamInfo(Zoom,"Zoom",FF_TYPE_STANDARD,0.0f);
        SetParamInfo(ThumbnailPort,"REST API Port",FF_TYPE_TEXT,"8080");
        SetParamInfo(PageSeek,"Page Seek",FF_TYPE_STANDARD,0.0f);
    }
    FFResult InitGL(const FFGLViewportStruct* vp) override {
        if (!shader.Compile(vertex,fragment) || !quad.Initialise()) return FF_FAIL;
        worker=std::thread(&Presentation::run,this);
        return CFFGLPlugin::InitGL(vp);
    }
    FFResult SetTextParameter(unsigned i,const char* value) override {
        std::lock_guard lock(mutex);
        if (i==Page) { page=value?value:""; return FF_SUCCESS; }
        if (i==ThumbnailPort) {
            const std::string selected=value?value:"";
            if (selected.empty()) {
                thumbnailPort.store(0);
                thumbnailPortText.clear();
                return FF_SUCCESS;
            }
            char* end=nullptr;
            const auto parsed=std::strtoul(selected.c_str(),&end,10);
            if (end==selected.c_str() || *end!='\0' || parsed>65535) return FF_FAIL;
            thumbnailPortText=selected;
            thumbnailPort.store(static_cast<std::uint16_t>(parsed));
            return FF_SUCCESS;
        }
        if (i!=File) return FF_FAIL;
        std::string selected=value?value:"";
        if (file==selected) return FF_SUCCESS;
        const auto extension=std::filesystem::u8path(selected).extension().string();
        const bool isPdf=extension.size()==4 && extension[0]=='.' &&
            (extension[1]=='p' || extension[1]=='P') && (extension[2]=='d' || extension[2]=='D') &&
            (extension[3]=='f' || extension[3]=='F');
        pdfFile.store(isPdf);
        seekPage.store(0);
        seekPageCount.store(0);
        file=selected;
        thumbnailRevision=thumbnailRefresh.fileOpened();
        playing=!file.empty();
        sender.clear(); active=nullptr; previousEvent=nextEvent=nullptr; ++generation; wake.notify_one();
        return FF_SUCCESS;
    }
    char* GetTextParameter(unsigned i) override {
        if (i==Page) return page.data();
        if (i==File) return file.data();
        if (i==ThumbnailPort) return thumbnailPortText.data();
        return nullptr;
    }
    float GetFloatParameter(unsigned i) override {
        if (i==SizeMode) return float(sizeMode.load());
        if (i==Zoom) return float(zoomPermille.load()-1000)/3000.0f;
        if (i==PageSeek) {
            const int count=seekPageCount.load();
            if (count<=1) return 0.0f;
            const int current=(std::max)(0,(std::min)(count-1,seekPage.load()));
            return float(current)/float(count-1);
        }
        return 0.0f;
    }
    char* GetParameterDisplay(unsigned i) override {
        if (i==Zoom) {
            std::snprintf(zoomDisplay.data(),zoomDisplay.size()+1,"%.1fx",float(zoomPermille.load())/1000.0f);
            return zoomDisplay.data();
        }
        if (i==PageSeek) {
            const int count=seekPageCount.load();
            const int last=(std::max)(0,count-1);
            const int current=(std::max)(0,(std::min)(last,seekPage.load()));
            std::snprintf(pageSeekDisplay,sizeof(pageSeekDisplay),"%d / %d",current,last);
            return pageSeekDisplay;
        }
        return CFFGLPlugin::GetParameterDisplay(i);
    }
    FFResult SetFloatParameter(unsigned i,float v) override {
        if (i==PageSeek) {
            if (!std::isfinite(v)) return FF_SUCCESS;
            const float normalized=(std::max)(0.0f,(std::min)(1.0f,v));
            std::lock_guard lock(mutex);
            if (!active) return FF_SUCCESS;
            const LONG count=InterlockedCompareExchange(&active->state->pageCount,0,0);
            if (count<=0) return FF_SUCCESS;
            const LONG target=1+static_cast<LONG>(normalized*float(count-1)+0.5f);
            const LONG current=InterlockedCompareExchange(&active->state->currentPage,0,0);
            if (target!=current) {
                InterlockedExchange(&active->state->requestedPage,target);
                InterlockedExchange(&active->state->scrollMicros,0);
                SetEvent(active->go);
            }
            return FF_SUCCESS;
        }
        if (i==SizeMode) {
            sizeMode.store(v<0.5f?0:(v<1.5f?1:2));
            std::lock_guard lock(mutex);
            if (active) {
                InterlockedExchange(&active->state->sizeMode,sizeMode.load());
                InterlockedExchange(&active->state->scrollMicros,0);
            }
            return FF_SUCCESS;
        }
        if (i==Zoom) {
            const float normalized=v<0.0f?0.0f:(v>1.0f?1.0f:v);
            zoomPermille.store(1000+static_cast<int>(normalized*3000.0f+0.5f));
            std::lock_guard lock(mutex);
            if (active) {
                InterlockedExchange(&active->state->zoomPermille,zoomPermille.load());
                InterlockedExchange(&active->state->scrollMicros,0);
            }
            return FF_SUCCESS;
        }
        if (v<.5f) return FF_SUCCESS;
        std::lock_guard lock(mutex);
        if (i==Previous && previousEvent) SetEvent(previousEvent);
        if (i==Next && nextEvent) SetEvent(nextEvent);
        if (i==Go && active) {
            char* end=nullptr;
            long target=strtol(page.c_str(),&end,10);
            if (target>0 && *end=='\0') {
                InterlockedExchange(&active->state->requestedPage,target);
                InterlockedExchange(&active->state->scrollMicros,0);
                SetEvent(active->go);
            }
        }
        if (i==Play || i==Stop) {
            playing=i==Play && !file.empty();
            seekPage.store(0);
            seekPageCount.store(0);
            sender.clear(); active=nullptr; previousEvent=nextEvent=nullptr; ++generation; wake.notify_one();
        }
        return FF_SUCCESS;
    }
    FFResult ProcessOpenGL(ProcessOpenGLStruct*) override {
        std::string target;
        bool loading{};
        float scrollPosition{};
        unsigned renderGeneration{};
        std::uint64_t renderRevision{};
        const auto renderThumbnailPort=thumbnailPort.load();
        GLint viewport[4]; glGetIntegerv(GL_VIEWPORT,viewport);
        {
            std::lock_guard lock(mutex);
            target=sender;
            loading=playing && !file.empty();
            renderGeneration=generation;
            renderRevision=thumbnailRevision;
            if (active) {
                const LONG current=InterlockedCompareExchange(&active->state->currentPage,0,0);
                const LONG count=InterlockedCompareExchange(&active->state->pageCount,0,0);
                seekPage.store(current>1?static_cast<int>(current-1):0);
                seekPageCount.store(count>0?static_cast<int>(count):0);
                InterlockedExchange(&active->state->outputWidth,std::max(1,viewport[2]));
                InterlockedExchange(&active->state->outputHeight,std::max(1,viewport[3]));
                InterlockedExchange(&active->state->sizeMode,sizeMode.load());
                InterlockedExchange(&active->state->zoomPermille,zoomPermille.load());
                scrollPosition=float(InterlockedCompareExchange(&active->state->scrollMicros,0,0))/1000000.0f;
            } else {
                seekPage.store(0);
                seekPageCount.store(0);
            }
        }
        if (connected!=target) {
            if (receiver) closeReceiver(receiver);
            receiver=target.empty()?nullptr:openReceiver(target.c_str());
            connected=target;
        }
        const GLfloat clear[4]{0.035f,0.045f,0.06f,1.0f};
        glClearBufferfv(GL_COLOR,0,clear);
        ffglex::ScopedSamplerActivation sampler(0);
        ffglex::Scoped2DTextureBinding binding(0);
        const bool received=receiver && bindFrame(receiver);
        if (received || loading) {
            ffglex::ScopedShaderBinding bind(shader.GetGLID());
            glUniform1f(shader.FindUniform("loaded"),received?1.0f:0.0f);
            glUniform1f(shader.FindUniform("seconds"),std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count());
            glUniform2f(shader.FindUniform("outputSize"),float(std::max(1,viewport[2])),float(std::max(1,viewport[3])));
            glUniform1f(shader.FindUniform("sizeMode"),float(sizeMode.load()));
            glUniform1f(shader.FindUniform("zoom"),float(zoomPermille.load())/1000.0f);
            glUniform1f(shader.FindUniform("scrollPosition"),scrollPosition);
            glUniform1f(shader.FindUniform("scrollEnabled"),pdfFile.load()?1.0f:0.0f);
            quad.Draw();
            if (received) unbindFrame(receiver);
        }
        if (received && renderThumbnailPort && thumbnailRefresh.firstFrameReady(renderRevision)) {
            std::lock_guard lock(mutex);
            if (!closing && generation==renderGeneration && thumbnailRevision==renderRevision) {
                thumbnailUpdateGeneration=renderGeneration;
                thumbnailUpdatePort=renderThumbnailPort;
                thumbnailUpdatePending=true;
                wake.notify_one();
            }
        }
        return FF_SUCCESS;
    }
    FFResult DeInitGL() override {
        { std::lock_guard lock(mutex); closing=true; wake.notify_one(); }
        if (worker.joinable()) worker.join();
        if (receiver) { closeReceiver(receiver); receiver=nullptr; }
        shader.FreeGLResources(); quad.Release();
        return FF_SUCCESS;
    }
};
CFFGLPluginInfo info(PluginFactory<Presentation>,"GPs9","OpenDeck",2,1,0,1,FF_SOURCE,
    "Local PDF and PowerPoint slideshow","OpenDeck");
}
