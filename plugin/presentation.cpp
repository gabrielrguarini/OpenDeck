#include <FFGLSDK.h>
#include <windows.h>
#include "../include/opendeck-session.h"
#include "../include/opendeck-thumbnail-http.h"
#include "../include/opendeck-thumbnail-refresh.h"
#include "../include/opendeck-idle-thumbnail.h"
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
#include <vector>

void* openReceiver(const char*);
bool bindFrame(void*);
void unbindFrame(void*);
void closeReceiver(void*);
extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace {
enum Parameter { PageSeek, File, Previous, Next, Play, Stop, Page, Go, SizeMode, Zoom };
std::atomic<unsigned long> serial{0};
std::atomic<int> sizeMode{1}, zoomPermille{1000};
constexpr std::uint16_t thumbnailApiPort=8080;
const char* vertex = R"(#version 410 core
layout(location=0) in vec4 p; layout(location=1) in vec2 t;
out vec2 uv; void main(){gl_Position=p; uv=vec2(t.x,1.-t.y);})";
const char* fragment = R"(#version 410 core
uniform sampler2D frame; uniform vec2 outputSize; uniform float sizeMode; uniform float zoom; uniform float scrollPosition; uniform float scrollEnabled; in vec2 uv; out vec4 color;
void main(){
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

std::vector<CFFGLColor> makeIdleThumbnailPixels() {
    std::vector<CFFGLColor> pixels;
    pixels.reserve(opendeck::idle_thumbnail::width*opendeck::idle_thumbnail::height);
    for (std::size_t i=0;i<sizeof(opendeck::idle_thumbnail::rgba);i+=4) {
        pixels.emplace_back(opendeck::idle_thumbnail::rgba[i],opendeck::idle_thumbnail::rgba[i+1],
            opendeck::idle_thumbnail::rgba[i+2],opendeck::idle_thumbnail::rgba[i+3]);
    }
    return pixels;
}
CFFGLThumbnailInfo embeddedThumbnail(opendeck::idle_thumbnail::width,opendeck::idle_thumbnail::height,
    makeIdleThumbnailPixels());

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
    char pageSeekDisplay[16]="1";
    bool closing=false, playing=false;
    bool thumbnailUpdatePending=false;
    unsigned thumbnailUpdateGeneration{};
    std::uint16_t thumbnailUpdatePort{thumbnailApiPort};
    std::uint64_t thumbnailRevision{};
    opendeck::ThumbnailRefreshGate thumbnailRefresh;
    std::atomic<bool> pdfFile{false};
    std::atomic<int> seekPage{0}, seekPageCount{0};
    unsigned generation=0;
    HANDLE previousEvent{},nextEvent{};
    Session* active{};
    void* receiver{};
    GLuint idleTexture{};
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
        SetParamInfo(PageSeek,"Page Seek",FF_TYPE_STANDARD,0.0f);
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
    }
    FFResult InitGL(const FFGLViewportStruct* vp) override {
        if (!shader.Compile(vertex,fragment) || !quad.Initialise()) return FF_FAIL;
        GLint previousTexture{}, previousUnpackAlignment{};
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&previousUnpackAlignment);
        {
            ffglex::ScopedSamplerActivation sampler(0);
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousTexture);
            glGenTextures(1,&idleTexture);
            glBindTexture(GL_TEXTURE_2D,idleTexture);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,opendeck::idle_thumbnail::width,
                opendeck::idle_thumbnail::height,0,GL_RGBA,GL_UNSIGNED_BYTE,opendeck::idle_thumbnail::rgba);
            glBindTexture(GL_TEXTURE_2D,previousTexture);
            glPixelStorei(GL_UNPACK_ALIGNMENT,previousUnpackAlignment);
        }
        if (!idleTexture) {
            shader.FreeGLResources(); quad.Release();
            return FF_FAIL;
        }
        worker=std::thread(&Presentation::run,this);
        return CFFGLPlugin::InitGL(vp);
    }
    FFResult SetTextParameter(unsigned i,const char* value) override {
        std::lock_guard lock(mutex);
        if (i==Page) { page=value?value:""; return FF_SUCCESS; }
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
            const int current=count>0?(std::max)(1,(std::min)(count,seekPage.load()+1)):1;
            std::snprintf(pageSeekDisplay,sizeof(pageSeekDisplay),"%d",current);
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
        float scrollPosition{};
        unsigned renderGeneration{};
        std::uint64_t renderRevision{};
        const auto renderThumbnailPort=thumbnailApiPort;
        GLint viewport[4]; glGetIntegerv(GL_VIEWPORT,viewport);
        {
            std::lock_guard lock(mutex);
            target=sender;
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
        if (!received) glBindTexture(GL_TEXTURE_2D,idleTexture);
        if (received || idleTexture) {
            ffglex::ScopedShaderBinding bind(shader.GetGLID());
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
        if (idleTexture) { glDeleteTextures(1,&idleTexture); idleTexture=0; }
        shader.FreeGLResources(); quad.Release();
        return FF_SUCCESS;
    }
};
CFFGLPluginInfo info(PluginFactory<Presentation>,"GPs9","OpenDeck",2,1,0,1,FF_SOURCE,
    "Local PDF and PowerPoint slideshow","OpenDeck");
}
