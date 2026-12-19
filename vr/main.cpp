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
#include <cstdio>
#define CHECK(x) if(XR_FAILED(x)){__android_log_print(ANDROID_LOG_ERROR,"RuhrgebietXR","Failed: %s",#x);return;}
struct Eye { XrSwapchain chain{}; int w{},h{}; std::vector<XrSwapchainImageOpenGLESKHR> images; };

#include <cmath>
struct V {float x,y,z;};
static V rotate(XrQuaternionf q,V v){V u{q.x,q.y,q.z};V t{2*(u.y*v.z-u.z*v.y),2*(u.z*v.x-u.x*v.z),2*(u.x*v.y-u.y*v.x)};return {v.x+q.w*t.x+u.y*t.z-u.z*t.y,v.y+q.w*t.y+u.z*t.x-u.x*t.z,v.z+q.w*t.z+u.x*t.y-u.y*t.x};}
static GLuint program,vao,vbo;
static V walk{0,0,0}; static float yaw=0; 
static V world(V p);
struct Obstacle {float x,z,w,d;};
static std::vector<Obstacle> obstacles;
static bool blocked(float x,float z){if(fabsf(x)>48||fabsf(z)>58)return true;for(auto a:obstacles)if(x>a.x-.28f&&x<a.x+a.w+.28f&&z>a.z-.28f&&z<a.z+a.d+.28f)return true;return false;}
static void movePlayer(float dx,float dz,V head){V p=world(head);if(!blocked(p.x+dx,p.z))walk.x+=dx;p=world(head);if(!blocked(p.x,p.z+dz))walk.z+=dz;}
static XrPosef hands[2]; static bool handValid[2]{};
static V world(V p){return {walk.x+cosf(yaw)*p.x+sinf(yaw)*p.z,p.y,walk.z-sinf(yaw)*p.x+cosf(yaw)*p.z};}
static XrQuaternionf worldQ(XrQuaternionf q){float s=sinf(yaw/2),c=cosf(yaw/2);return {c*q.x+s*q.z,c*q.y+s*q.w,c*q.z-s*q.x,c*q.w-s*q.y};}

static void setupScene(){
 for(int i=-5;i<6;i++){float z=i*8.f;obstacles.push_back({-10,z,5,6});obstacles.push_back({5,z,5,6});}obstacles.push_back({-.8f,-4,1.6f,1.3f});
 const char* vs="#version 300 es\nlayout(location=0) in vec3 p; layout(location=1) in vec3 c; out vec3 col; void main(){gl_Position=vec4(p,1.0);col=c;}";
 const char* fs="#version 300 es\nprecision mediump float; in vec3 col; out vec4 color; void main(){color=vec4(col,1.0);}";
 GLuint a=glCreateShader(GL_VERTEX_SHADER),b=glCreateShader(GL_FRAGMENT_SHADER);glShaderSource(a,1,&vs,nullptr);glCompileShader(a);glShaderSource(b,1,&fs,nullptr);glCompileShader(b);program=glCreateProgram();glAttachShader(program,a);glAttachShader(program,b);glLinkProgram(program);glDeleteShader(a);glDeleteShader(b);glGenVertexArrays(1,&vao);glGenBuffers(1,&vbo);
}
static void scene(XrView view){
 V pos=world({view.pose.position.x,view.pose.position.y,view.pose.position.z});view.pose.position={pos.x,pos.y,pos.z};view.pose.orientation=worldQ(view.pose.orientation);
 std::vector<float> data;
 auto q=view.pose.orientation;q.x=-q.x;q.y=-q.y;q.z=-q.z;
 float l=tan(view.fov.angleLeft),r=tan(view.fov.angleRight),b=tan(view.fov.angleDown),t=tan(view.fov.angleUp);
 auto cam=[&](V p){return rotate(q,{p.x-view.pose.position.x,p.y-view.pose.position.y,p.z-view.pose.position.z});};
 auto tri=[&](V a,V b0,V c,V color){
 std::vector<V> in={cam(a),cam(b0),cam(c)},out;
 for(int i=0;i<3;i++){V p=in[i],n=in[(i+1)%3];bool ip=p.z<-.08f,in0=n.z<-.08f;if(ip)out.push_back(p);if(ip!=in0){float k=(-.08f-p.z)/(n.z-p.z);out.push_back({p.x+k*(n.x-p.x),p.y+k*(n.y-p.y),-.08f});}}
 auto emit=[&](V p){float z=-p.z;data.insert(data.end(),{(2*p.x/z-r-l)/(r-l),(2*p.y/z-t-b)/(t-b),1.0f-.16f/z,color.x,color.y,color.z});};
 for(size_t i=1;i+1<out.size();i++){emit(out[0]);emit(out[i]);emit(out[i+1]);}
 };
 auto quad=[&](V a,V b,V c,V d,V col){tri(a,b,c,col);tri(a,c,d,col);};
 auto box=[&](float x,float y,float z,float w,float h,float d,V col){V p[8]={{x,y,z},{x+w,y,z},{x+w,y+h,z},{x,y+h,z},{x,y,z+d},{x+w,y,z+d},{x+w,y+h,z+d},{x,y+h,z+d}};int faces[6][4]={{0,1,2,3},{4,5,6,7},{0,4,7,3},{1,5,6,2},{3,2,6,7},{0,1,5,4}};for(int i=0;i<6;i++){float k=i==4?1.15f:(i==2||i==3?.72f:1.f);auto f=faces[i];quad(p[f[0]],p[f[1]],p[f[2]],p[f[3]],{col.x*k,col.y*k,col.z*k});}};
 box(-50,-1.7,-60,100,.1,120,{.28,.32,.28});box(-3,-1.59,-60,6,.03,120,{.16,.17,.19});
 for(int i=-5;i<6;i++){float z=i*8.f;box(-10,-1.55,z,5,5+(i&1)*2,6,{.55,.47,.38});box(5,-1.55,z,5,6,6,{.43,.48,.53});box(-.07,-1.55,z,.14,.02,3,{.85,.78,.5});for(int j=0;j<3;j++){box(-5.01f,-.5f+j*1.5f,z+.6f,.03,.8,1.2,{.12,.22,.28});box(4.98f,-.5f+j*1.5f,z+.6f,.03,.8,1.2,{.12,.22,.28});}}
 box(-.8,-1.55,-4,1.6,1.1,1.3,{.45,.32,.18});
 for(int i=0;i<2;i++)if(handValid[i]){auto p=hands[i].position;auto q=hands[i].orientation;V v[8];for(int j=0;j<8;j++){V a=rotate(q,{(j&1)?.035f:-.035f,(j&2)?.045f:-.045f,(j&4)?.065f:-.065f});v[j]=world({p.x+a.x,p.y+a.y,p.z+a.z});}int faces[6][4]={{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};for(auto& f:faces)quad(v[f[0]],v[f[1]],v[f[2]],v[f[3]],i?V{.18,.38,.8}:V{.8,.4,.15});}
 glUseProgram(program);glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,data.size()*sizeof(float),data.data(),GL_STREAM_DRAW);glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),nullptr);glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)(3*sizeof(float)));glDrawArrays(GL_TRIANGLES,0,data.size()/6);
}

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
 XrActionSetCreateInfo asi{XR_TYPE_ACTION_SET_CREATE_INFO};strcpy(asi.actionSetName,"gameplay");strcpy(asi.localizedActionSetName,"Gameplay");XrActionSet actions{};CHECK(xrCreateActionSet(instance,&asi,&actions));
 XrPath hp[2],profile,sticks[2],grips[2];const char* side[2]={"left","right"};
 for(int i=0;i<2;i++){char p[128];snprintf(p,sizeof(p),"/user/hand/%s",side[i]);CHECK(xrStringToPath(instance,p,&hp[i]));snprintf(p,sizeof(p),"/user/hand/%s/input/thumbstick",side[i]);CHECK(xrStringToPath(instance,p,&sticks[i]));snprintf(p,sizeof(p),"/user/hand/%s/input/grip/pose",side[i]);CHECK(xrStringToPath(instance,p,&grips[i]));}
 XrActionCreateInfo aci{XR_TYPE_ACTION_CREATE_INFO};aci.countSubactionPaths=2;aci.subactionPaths=hp;aci.actionType=XR_ACTION_TYPE_VECTOR2F_INPUT;strcpy(aci.actionName,"stick");strcpy(aci.localizedActionName,"Thumbstick");XrAction stick{};CHECK(xrCreateAction(actions,&aci,&stick));
 aci.actionType=XR_ACTION_TYPE_POSE_INPUT;strcpy(aci.actionName,"grip");strcpy(aci.localizedActionName,"Grip pose");XrAction grip{};CHECK(xrCreateAction(actions,&aci,&grip));
 CHECK(xrStringToPath(instance,"/interaction_profiles/oculus/touch_controller",&profile));XrActionSuggestedBinding bindings[4]={{stick,sticks[0]},{stick,sticks[1]},{grip,grips[0]},{grip,grips[1]}};XrInteractionProfileSuggestedBinding sb{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};sb.interactionProfile=profile;sb.countSuggestedBindings=4;sb.suggestedBindings=bindings;CHECK(xrSuggestInteractionProfileBindings(instance,&sb));
 XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};attach.countActionSets=1;attach.actionSets=&actions;CHECK(xrAttachSessionActionSets(session,&attach));XrSpace handSpace[2]{};for(int i=0;i<2;i++){XrActionSpaceCreateInfo a{XR_TYPE_ACTION_SPACE_CREATE_INFO};a.action=grip;a.subactionPath=hp[i];a.poseInActionSpace.orientation.w=1;CHECK(xrCreateActionSpace(session,&a,&handSpace[i]));}
 uint32_t count=0;CHECK(xrEnumerateViewConfigurationViews(instance,sys,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,0,&count,nullptr));if(count!=2)return;
 std::vector<XrViewConfigurationView> configs(count,{XR_TYPE_VIEW_CONFIGURATION_VIEW});CHECK(xrEnumerateViewConfigurationViews(instance,sys,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,count,&count,configs.data()));
 uint32_t nf=0;CHECK(xrEnumerateSwapchainFormats(session,0,&nf,nullptr));std::vector<int64_t> formats(nf);CHECK(xrEnumerateSwapchainFormats(session,nf,&nf,formats.data()));int64_t fmt=0;for(auto f:formats)if(f==GL_RGBA8||f==GL_SRGB8_ALPHA8){fmt=f;break;}if(!fmt)return;
 Eye eyes[2];for(int i=0;i<2;i++){auto& e=eyes[i];e.w=configs[i].recommendedImageRectWidth;e.h=configs[i].recommendedImageRectHeight;XrSwapchainCreateInfo s{XR_TYPE_SWAPCHAIN_CREATE_INFO};s.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;s.format=fmt;s.sampleCount=1;s.width=e.w;s.height=e.h;s.faceCount=1;s.arraySize=1;s.mipCount=1;CHECK(xrCreateSwapchain(session,&s,&e.chain));uint32_t m=0;CHECK(xrEnumerateSwapchainImages(e.chain,0,&m,nullptr));e.images.resize(m,{XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});CHECK(xrEnumerateSwapchainImages(e.chain,m,&m,(XrSwapchainImageBaseHeader*)e.images.data()));}
 setupScene();GLuint fb;glGenFramebuffers(1,&fb);GLuint depths[2];glGenRenderbuffers(2,depths);for(int i=0;i<2;i++){glBindRenderbuffer(GL_RENDERBUFFER,depths[i]);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,eyes[i].w,eyes[i].h);}bool running=false,quit=false;
 while(!app->destroyRequested&&!quit){
 int events;android_poll_source* source;while(ALooper_pollOnce(running?0:20,nullptr,&events,(void**)&source)>=0){if(source)source->process(app,source);if(app->destroyRequested)break;}
 XrEventDataBuffer ev{XR_TYPE_EVENT_DATA_BUFFER};while(xrPollEvent(instance,&ev)==XR_SUCCESS){if(ev.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){auto st=((XrEventDataSessionStateChanged*)&ev)->state;if(st==XR_SESSION_STATE_READY){XrSessionBeginInfo b{XR_TYPE_SESSION_BEGIN_INFO};b.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;CHECK(xrBeginSession(session,&b));running=true;}if(st==XR_SESSION_STATE_STOPPING){running=false;xrEndSession(session);}if(st==XR_SESSION_STATE_EXITING||st==XR_SESSION_STATE_LOSS_PENDING)quit=true;}ev={XR_TYPE_EVENT_DATA_BUFFER};}
 if(!running||quit)continue;
 XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};XrFrameState fs{XR_TYPE_FRAME_STATE};CHECK(xrWaitFrame(session,&wi,&fs));XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};CHECK(xrBeginFrame(session,&bi));
 XrCompositionLayerProjectionView pv[2]={{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};layer.space=space;layer.viewCount=2;layer.views=pv;
 XrView views[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};XrViewLocateInfo vl{XR_TYPE_VIEW_LOCATE_INFO};vl.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;vl.displayTime=fs.predictedDisplayTime;vl.space=space;XrViewState vs{XR_TYPE_VIEW_STATE};uint32_t vc=0;CHECK(xrLocateViews(session,&vl,&vs,2,&vc,views));
 XrActiveActionSet active{actions,XR_NULL_PATH};XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};sync.countActiveActionSets=1;sync.activeActionSets=&active;
 if(xrSyncActions(session,&sync)==XR_SUCCESS){XrVector2f axes[2]{};for(int i=0;i<2;i++){XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};get.action=stick;get.subactionPath=hp[i];XrActionStateVector2f state{XR_TYPE_ACTION_STATE_VECTOR2F};if(xrGetActionStateVector2f(session,&get,&state)==XR_SUCCESS&&state.isActive)axes[i]=state.currentState;XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};handValid[i]=xrLocateSpace(handSpace[i],space,fs.predictedDisplayTime,&loc)==XR_SUCCESS&&(loc.locationFlags&XR_SPACE_LOCATION_POSITION_VALID_BIT)&&(loc.locationFlags&XR_SPACE_LOCATION_ORIENTATION_VALID_BIT);if(handValid[i])hands[i]=loc.pose;}
 if(vc==2){V head{views[0].pose.position.x,0,views[0].pose.position.z};if(fabsf(axes[1].x)>.18f){V before=world(head);yaw-=2.617994f*axes[1].x*fminf(.05f,fs.predictedDisplayPeriod*1e-9f);V after=world(head);walk.x+=before.x-after.x;walk.z+=before.z-after.z;}V forward=rotate(worldQ(views[0].pose.orientation),{0,0,-1});float len=sqrtf(forward.x*forward.x+forward.z*forward.z);if(len>.01f){forward.x/=len;forward.z/=len;float dt=fminf(.05f,fs.predictedDisplayPeriod*1e-9f);float x=fabsf(axes[0].x)>.18f?axes[0].x:0,y=fabsf(axes[0].y)>.18f?axes[0].y:0;movePlayer(2*dt*(forward.x*y-forward.z*x),2*dt*(forward.z*y+forward.x*x),head);}}}
 else {handValid[0]=handValid[1]=false;}
 bool render=fs.shouldRender&&vc==2&&(vs.viewStateFlags&XR_VIEW_STATE_ORIENTATION_VALID_BIT);
 if(render)for(int i=0;i<2;i++){auto& e=eyes[i];uint32_t idx;XrSwapchainImageAcquireInfo ac{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};CHECK(xrAcquireSwapchainImage(e.chain,&ac,&idx));XrSwapchainImageWaitInfo sw{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};sw.timeout=XR_INFINITE_DURATION;CHECK(xrWaitSwapchainImage(e.chain,&sw));glBindFramebuffer(GL_FRAMEBUFFER,fb);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,e.images[idx].image,0);glViewport(0,0,e.w,e.h);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depths[i]);glEnable(GL_DEPTH_TEST);glClearColor(.35f,.48f,.62f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);scene(views[i]);glFlush();XrSwapchainImageReleaseInfo re{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};CHECK(xrReleaseSwapchainImage(e.chain,&re));pv[i].pose=views[i].pose;pv[i].fov=views[i].fov;pv[i].subImage.swapchain=e.chain;pv[i].subImage.imageRect.extent={e.w,e.h};}
 const XrCompositionLayerBaseHeader* layers[]={ (const XrCompositionLayerBaseHeader*)&layer };XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};end.displayTime=fs.predictedDisplayTime;end.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;end.layerCount=render?1:0;end.layers=render?layers:nullptr;CHECK(xrEndFrame(session,&end));
 }
 xrDestroySession(session);xrDestroyInstance(instance);eglTerminate(d);
}
