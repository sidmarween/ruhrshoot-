#include <android_native_app_glue.h>
#include <android/log.h>
#include <jni.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <vector>
#include <cstring>
#define CHECK(x) if(XR_FAILED(x)){__android_log_print(ANDROID_LOG_ERROR,"RuhrgebietXR","Failed: %s",#x);return;}
struct Eye { XrSwapchain chain{}; int w{},h{}; std::vector<XrSwapchainImageOpenGLESKHR> images; };
void android_main(android_app* app){
 PFN_xrInitializeLoaderKHR init{};
 xrGetInstanceProcAddr(XR_NULL_HANDLE,"xrInitializeLoaderKHR",(PFN_xrVoidFunction*)&init);
 XrLoaderInitInfoAndroidKHR li{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};li.applicationVM=app->activity->vm;li.applicationContext=app->activity->clazz;
 if(init) CHECK(init((XrLoaderInitInfoBaseHeaderKHR*)&li));
 const char* exts[]={XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME};
 XrInstanceCreateInfoAndroidKHR ai{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};ai.applicationVM=app->activity->vm;ai.applicationActivity=app->activity->clazz;
 XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};ci.next=&ai;strcpy(ci.applicationInfo.applicationName,"Ruhrgebiet XR Test");ci.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,34);ci.enabledExtensionCount=2;ci.enabledExtensionNames=exts;
 XrInstance instance{};CHECK(xrCreateInstance(&ci,&instance));
 XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};si.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;XrSystemId sys{};CHECK(xrGetSystem(instance,&si,&sys));
 PFN_xrGetOpenGLESGraphicsRequirementsKHR req{};CHECK(xrGetInstanceProcAddr(instance,"xrGetOpenGLESGraphicsRequirementsKHR",(PFN_xrVoidFunction*)&req));XrGraphicsRequirementsOpenGLESKHR gr{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};CHECK(req(instance,sys,&gr));
 EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);eglInitialize(d,nullptr,nullptr);eglBindAPI(EGL_OPENGL_ES_API);
 EGLint attrs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};EGLConfig cfg{};EGLint n{};if(!eglChooseConfig(d,attrs,&cfg,1,&n)||!n)return;
 EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};EGLContext ctx=eglCreateContext(d,cfg,EGL_NO_CONTEXT,ca);EGLint pa[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};EGLSurface surf=eglCreatePbufferSurface(d,cfg,pa);if(!eglMakeCurrent(d,surf,surf,ctx))return;
 XrGraphicsBindingOpenGLESAndroidKHR gb{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};gb.display=d;gb.config=cfg;gb.context=ctx;
 XrSessionCreateInfo sc{XR_TYPE_SESSION_CREATE_INFO};sc.next=&gb;sc.systemId=sys;XrSession session{};CHECK(xrCreateSession(instance,&sc,&session));
 XrReferenceSpaceCreateInfo rs{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};rs.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;rs.poseInReferenceSpace.orientation.w=1;XrSpace space{};CHECK(xrCreateReferenceSpace(session,&rs,&space));
 uint32_t count=0;CHECK(xrEnumerateViewConfigurationViews(instance,sys,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,0,&count,nullptr));if(count!=2)return;
 std::vector<XrViewConfigurationView> configs(count,{XR_TYPE_VIEW_CONFIGURATION_VIEW});CHECK(xrEnumerateViewConfigurationViews(instance,sys,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,count,&count,configs.data()));
 uint32_t nf=0;CHECK(xrEnumerateSwapchainFormats(session,0,&nf,nullptr));std::vector<int64_t> formats(nf);CHECK(xrEnumerateSwapchainFormats(session,nf,&nf,formats.data()));int64_t fmt=0;for(auto f:formats)if(f==GL_RGBA8||f==GL_SRGB8_ALPHA8){fmt=f;break;}if(!fmt)return;
 Eye eyes[2];for(int i=0;i<2;i++){auto& e=eyes[i];e.w=configs[i].recommendedImageRectWidth;e.h=configs[i].recommendedImageRectHeight;XrSwapchainCreateInfo s{XR_TYPE_SWAPCHAIN_CREATE_INFO};s.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;s.format=fmt;s.sampleCount=1;s.width=e.w;s.height=e.h;s.faceCount=1;s.arraySize=1;s.mipCount=1;CHECK(xrCreateSwapchain(session,&s,&e.chain));uint32_t m=0;CHECK(xrEnumerateSwapchainImages(e.chain,0,&m,nullptr));e.images.resize(m,{XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});CHECK(xrEnumerateSwapchainImages(e.chain,m,&m,(XrSwapchainImageBaseHeader*)e.images.data()));}
 GLuint fb;glGenFramebuffers(1,&fb);bool running=false,quit=false;
 while(!app->destroyRequested&&!quit){
 int events;android_poll_source* source;while(ALooper_pollOnce(running?0:20,nullptr,&events,(void**)&source)>=0){if(source)source->process(app,source);if(app->destroyRequested)break;}
 XrEventDataBuffer ev{XR_TYPE_EVENT_DATA_BUFFER};while(xrPollEvent(instance,&ev)==XR_SUCCESS){if(ev.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){auto st=((XrEventDataSessionStateChanged*)&ev)->state;if(st==XR_SESSION_STATE_READY){XrSessionBeginInfo b{XR_TYPE_SESSION_BEGIN_INFO};b.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;CHECK(xrBeginSession(session,&b));running=true;}if(st==XR_SESSION_STATE_STOPPING){running=false;xrEndSession(session);}if(st==XR_SESSION_STATE_EXITING||st==XR_SESSION_STATE_LOSS_PENDING)quit=true;}ev={XR_TYPE_EVENT_DATA_BUFFER};}
 if(!running||quit)continue;
 XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};XrFrameState fs{XR_TYPE_FRAME_STATE};CHECK(xrWaitFrame(session,&wi,&fs));XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};CHECK(xrBeginFrame(session,&bi));
 XrCompositionLayerProjectionView pv[2]={{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};layer.space=space;layer.viewCount=2;layer.views=pv;
 XrView views[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};XrViewLocateInfo vl{XR_TYPE_VIEW_LOCATE_INFO};vl.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;vl.displayTime=fs.predictedDisplayTime;vl.space=space;XrViewState vs{XR_TYPE_VIEW_STATE};uint32_t vc=0;CHECK(xrLocateViews(session,&vl,&vs,2,&vc,views));
 bool render=fs.shouldRender&&vc==2&&(vs.viewStateFlags&XR_VIEW_STATE_ORIENTATION_VALID_BIT);
 if(render)for(int i=0;i<2;i++){auto& e=eyes[i];uint32_t idx;XrSwapchainImageAcquireInfo ac{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};CHECK(xrAcquireSwapchainImage(e.chain,&ac,&idx));XrSwapchainImageWaitInfo sw{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};sw.timeout=XR_INFINITE_DURATION;CHECK(xrWaitSwapchainImage(e.chain,&sw));glBindFramebuffer(GL_FRAMEBUFFER,fb);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,e.images[idx].image,0);glViewport(0,0,e.w,e.h);glClearColor(.08f,.18f,.24f,1);glClear(GL_COLOR_BUFFER_BIT);glEnable(GL_SCISSOR_TEST);glScissor(e.w/4,e.h/3,e.w/2,e.h/3);glClearColor(.15f,.65f,.35f,1);glClear(GL_COLOR_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);glFlush();XrSwapchainImageReleaseInfo re{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};CHECK(xrReleaseSwapchainImage(e.chain,&re));pv[i].pose=views[i].pose;pv[i].fov=views[i].fov;pv[i].subImage.swapchain=e.chain;pv[i].subImage.imageRect.extent={e.w,e.h};}
 const XrCompositionLayerBaseHeader* layers[]={ (const XrCompositionLayerBaseHeader*)&layer };XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};end.displayTime=fs.predictedDisplayTime;end.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;end.layerCount=render?1:0;end.layers=render?layers:nullptr;CHECK(xrEndFrame(session,&end));
 }
 xrDestroySession(session);xrDestroyInstance(instance);eglTerminate(d);
}
