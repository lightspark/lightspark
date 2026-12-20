/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2009-2013  Alessandro Pignotti (a.pignotti@sssup.it)

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU Lesser General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
**************************************************************************/

#include "scripting/abc.h"
#include "scripting/class.h"
#include "scripting/flash/geom/Rectangle.h"
#include "scripting/flash/display/Bitmap.h"
#include "scripting/flash/display/BitmapContainer.h"
#include "scripting/flash/display/NativeWindow.h"
#include "scripting/flash/display/RootMovieClip.h"
#include "scripting/flash/display/Stage.h"
#include "scripting/flash/system/ApplicationDomain.h"
#include "parsing/textfile.h"
#include "backends/cachedsurface.h"
#include "backends/rendering.h"
#include "backends/input.h"
#include "compat.h"
#include <sstream>
#include <unistd.h>
#include "3rdparty/nanovg/src/nanovg.h"
#include "utils/filesystem.h"

#ifdef _WIN32
#   define WIN32_LEAN_AND_MEAN
#	include <windows.h>
#endif

using namespace lightspark;
using namespace std;


DEFINE_AND_INITIALIZE_TLS(renderThread);
RenderThread* lightspark::getRenderThread()
{
	RenderThread* ret = (RenderThread*)tls_get(renderThread);
	/* If this is NULL, then you are not calling from the render thread,
	 * which is disallowed! (OpenGL is not threadsafe)
	 */
	assert(ret);
	return ret;
}

void RenderThread::wait()
{
	if(status==STARTED)
	{
		stopMe=true;
		//Signal potentially blocking semaphore
		event.signal();
		SDL_WaitThread(t,nullptr);
	}
}

RenderThread::RenderThread(SystemState* s)
	:GLRenderContext()
	,m_sys(s)
	,status(CREATED)
	,prevUploadJob(nullptr)
	,renderNeeded(false)
	,uploadNeeded(false)
	,resizeNeeded(false)
	,newTextureNeeded(false)
	,canrender(false)
	,event(0)
	,newWidth(0)
	,newHeight(0)
	,scaleX(1)
	,scaleY(1)
	,offsetX(0)
	,offsetY(0)
	,tempBufferAcquired(false)
	,frameCount(0)
	,secsCount(0)
	,initialized(0)
	,refreshNeeded(false)
	,renderToBitmapContainerNeeded(false)
	,renderToBitmapContainerWait(false)
	,comparisonneeded(false)
	,screenshotneeded(false)
	,inSettings(false)
#ifdef ENABLE_CAIRO
	,cairoTextureContext(nullptr)
#endif
{
	LOG(LOG_INFO,"RenderThread this=" << this);
#ifdef _WIN32
	fontPath = "TimesNewRoman.ttf";
#else
	fontPath = "Serif";
#endif
	time_s=compat_msectiming();
}

void RenderThread::start(EngineData* data)
{
	status=STARTED;
	engineData=data;
	t = SDL_CreateThread(RenderThread::worker,"RenderThread",this);
}

void RenderThread::stop()
{
	initialized.signal();
}

RenderThread::~RenderThread()
{
	wait();
	m_sys->removeJob(this);
	LOG(LOG_INFO,"~RenderThread this=" << this);
}

void RenderThread::handleNewTexture()
{
	//Find if any largeTexture is not initialized
	Locker l(mutexLargeTexture);
	for(uint32_t i=0;i<largeTextures.size();i++)
	{
		if(largeTextures[i].id==(uint32_t)-1)
			largeTextures[i].id=allocateNewGLTexture();
	}
	newTextureNeeded=false;
}

void RenderThread::finalizeUpload()
{
	ITextureUploadable* u=prevUploadJob;
	uint32_t w,h;
	u->sizeNeeded(w,h);
	TextureChunk& tex=u->getTexture();
	u->contentScale(tex.xContentScale, tex.yContentScale);
	u->contentOffset(tex.xOffset, tex.yOffset);
	loadChunkBGRA(tex, w, h, u->upload(false));
	u->uploadFence();
	prevUploadJob=nullptr;
}

void RenderThread::handleUpload()
{
	ITextureUploadable* u=getUploadJob();
	assert(u);
	uint32_t w,h;
	u->sizeNeeded(w,h);

	//force creation of buffer if neccessary
	u->upload(true);
	//Get the texture to be sure it's allocated when the upload comes
	u->getTexture();
	prevUploadJob=u;
}

/*
 * Create an OpenGL context, load shaders and setup FBO
 */
void RenderThread::init()
{
	/* This will call initialized.signal() when lighter goes out of scope */
	SemaphoreLighter lighter(initialized);

	windowWidth=currentframebufferWidth=engineData->width;
	windowHeight=currentframebufferHeight=engineData->height;

	engineData->InitOpenGL();
	commonGLInit();
	commonGLResize();

}

int RenderThread::worker(void* d)
{
	RenderThread *th = (RenderThread *)d;
	setTLSSys(th->m_sys);
	setTLSWorker(th->m_sys->worker);
	/* set TLS variable for getRenderThread() */
	tls_set(renderThread, th);

	ThreadProfile* profile=th->m_sys->allocateProfiler(RGB(200,0,0));
	profile->setTag("Render");
	try
	{
		th->init();

		ThreadProfile* profile=th->m_sys->allocateProfiler(RGB(200,0,0));
		profile->setTag("Render");

		th->engineData->exec_glEnable_GL_TEXTURE_2D();

		Chronometer chronometer;
		while(1)
		{
			if (!th->doRender(profile,&chronometer))
				break;
		}

		th->deinit();
	}
	catch(LightsparkException& e)
	{
		LOG(LOG_ERROR,"Exception in RenderThread, stopping rendering: " << e.what());
		//TODO: add a comandline switch to disable rendering. Then add that commandline switch
		//to the test runner script and uncomment the next line
		//m_sys->setError(e.cause);
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Exception in RenderThread, stopping rendering",e.what(),th->engineData->widget);
	}

	/* cleanup */
	//Keep addUploadJob from enqueueing
	th->status=TERMINATED;
	//Fence existing jobs
	th->mutexUploadJobs.lock();
	if(th->prevUploadJob)
		th->prevUploadJob->uploadFence();
	for(auto i=th->uploadJobs.begin(); i != th->uploadJobs.end(); ++i)
		(*i)->uploadFence();
	th->mutexUploadJobs.unlock();
	return 0;
}
extern uint32_t nanoVGGetTextureID(int image, EngineData* engineData);
extern void nanoVGCreateImage(BitmapContainer* container, EngineData* engineData);
extern int nanoVGCreateImageFromData(int width,int height, uint8_t* data, EngineData* engineData);
extern void nanoVGDeleteImage(int image, EngineData* engineData);
bool RenderThread::doRender(ThreadProfile* profile,Chronometer* chronometer)
{
	event.wait();
	if(m_sys->isShuttingDown() || this->stopMe)
	{
		// cleanup surfaces still waiting for refresh
		mutexRefreshSurfaces.lock();
		auto it = surfacesToRefresh.begin();
		while (it != surfacesToRefresh.end())
		{
			delete it->drawable;
			// ensure that the DisplayObject is checked for gc in vm thread
			if (getVm(m_sys))
				getVm(m_sys)->addDeletableObject(it->displayobject);
			it = surfacesToRefresh.erase(it);
		}
		mutexRefreshSurfaces.unlock();
		// cleanup bitmaps to render
		mutexRenderToBitmapContainer.lock();
		while (!bitmapContainerToRenderTo.empty())
		{
			auto containerlist = bitmapContainerToRenderTo.front();
			while (!containerlist.empty())
			{
				BitmapContainer* bmc = containerlist.front().getPtr();
				containerlist.pop();
				BitmapContainerRenderData* renderdata = bmc->swapRenderData();
				// destroy temporary bitmaps used for rendering
				renderdata->mutexRenderCallBitmaps.lock();
				while (!renderdata->rendercallBitmaps.empty())
				{
					(*renderdata->rendercallBitmaps.begin())->resetRenderCall();
					renderdata->rendercallBitmaps.pop_front();
				}
				renderdata->mutexRenderCallBitmaps.unlock();
			}
			bitmapContainerToRenderTo.pop();
		}
		mutexRenderToBitmapContainer.unlock();
		return false;
	}
	if (chronometer)
		chronometer->checkpoint();

	if(resizeNeeded)
	{
		//Order of the operations here matters for requestResize
		windowWidth=currentframebufferWidth=newWidth;
		windowHeight=currentframebufferHeight=newHeight;
		resizeNeeded=false;
		newWidth=0;
		newHeight=0;
		//End of order critical part
		LOG(LOG_INFO,"Window resized to " << windowWidth << 'x' << windowHeight);
		commonGLResize();
		m_sys->resizeCompleted();
		if (profile && chronometer)
			profile->accountTime(chronometer->checkpoint());
		return true;
	}
	if(newTextureNeeded)
		handleNewTexture();

	if(prevUploadJob)
		finalizeUpload();

	if (refreshNeeded || ACQUIRE_READ(renderToBitmapContainerNeeded))
	{
		Locker l(mutexRefreshSurfaces);
		auto it = surfacesToRefresh.begin();
		while (it != surfacesToRefresh.end())
		{
			it->displayobject->updateCachedSurface(it->drawable);
			it->displayobject->refreshSurfaceState();
			delete it->drawable;
			// ensure that the DisplayObject is checked for gc in vm thread
			if (getVm(m_sys))
				getVm(m_sys)->addDeletableObject(it->displayobject);
			it = surfacesToRefresh.erase(it);
		}
		refreshNeeded=false;
		renderNeeded=true;
	}

	if(uploadNeeded)
	{
		handleUpload();
		if (profile && chronometer)
			profile->accountTime(chronometer->checkpoint());
		return true;
	}

	while (RELEASE_WRITE_PREV_VALUE(renderToBitmapContainerNeeded,false))
	{
		mutexRenderToBitmapContainer.lock();

		bool wait = ACQUIRE_READ(renderToBitmapContainerWait);
		if (!wait)
			mutexRenderToBitmapContainer.unlock();
		while (!bitmapContainerToRenderTo.empty())
		{
			auto containerlist = bitmapContainerToRenderTo.front();
			while (!containerlist.empty())
			{
				BitmapContainer* bmc = containerlist.front().getPtr();
				assert(bmc);
				bmc->incRef();
				BitmapContainerRenderData* renderdata = bmc->swapRenderData();
				// upload all needed bitmaps to gpu
				auto itup = renderdata->uploads.begin();
				while (itup != renderdata->uploads.end())
				{
					ITextureUploadable* u = *itup;
					u->upload(true);
					TextureChunk& tex=u->getTexture();
					if(newTextureNeeded)
						handleNewTexture();
					uint32_t w,h;
					u->sizeNeeded(w,h);
					u->contentScale(tex.xContentScale, tex.yContentScale);
					u->contentOffset(tex.xOffset, tex.yOffset);
					loadChunkBGRA(tex, w, h, u->upload(false));
					u->uploadFence();
					itup = renderdata->uploads.erase(itup);
				}
				bool wasmodifiedTexture = bmc->getModifiedTexture();
				int w = bmc->getWidth();
				int h = bmc->getHeight();

				if (bmc->nanoVGImageHandle<0)
					nanoVGCreateImage(bmc,engineData);
				// setup texture to render to
				uint32_t bmTextureID;
				engineData->exec_glFrontFace(false);
				engineData->exec_glDrawBuffer_GL_BACK();
				engineData->exec_glUseProgram(gpu_program);
				bmTextureID = nanoVGGetTextureID(bmc->nanoVGImageHandle,engineData);
				// upload current content of bitmap container (no need for locking the bitmapcontainer as the worker thread is waiting until rendering is done)
				if (bmc->getModifiedData())
				{
					bmc->setModifiedData(false);
					engineData->exec_glTexImage2D_GL_TEXTURE_2D_GL_UNSIGNED_INT_8_8_8_8_HOST(0,w,h,0,bmc->getOriginalData());
				}
				uint32_t bmframebuffer = engineData->exec_glGenFramebuffer();
				engineData->exec_glBindTexture_GL_TEXTURE_2D(bmTextureID);
				engineData->exec_glBindFramebuffer_GL_FRAMEBUFFER(bmframebuffer);
				uint32_t bmrenderbuffer = engineData->exec_glGenRenderbuffer();
				engineData->exec_glBindRenderbuffer_GL_RENDERBUFFER(bmrenderbuffer);
				if (engineData->supportPackedDepthStencil)
				{
					engineData->exec_glRenderbufferStorage_GL_RENDERBUFFER_GL_DEPTH_STENCIL(w,h);
					engineData->exec_glFramebufferRenderbuffer_GL_FRAMEBUFFER_GL_DEPTH_STENCIL_ATTACHMENT(bmrenderbuffer);
				}
				else
				{
					engineData->exec_glRenderbufferStorage_GL_RENDERBUFFER_GL_STENCIL_INDEX8(w, h);
					engineData->exec_glFramebufferRenderbuffer_GL_FRAMEBUFFER_GL_STENCIL_ATTACHMENT(bmrenderbuffer);
				}
				engineData->exec_glFramebufferTexture2D_GL_FRAMEBUFFER(bmTextureID);
				engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MIN_FILTER_GL_NEAREST();
				engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MAG_FILTER_GL_NEAREST();
				baseFramebuffer=bmframebuffer;
				baseRenderbuffer=bmrenderbuffer;
				flipvertical=false; // avoid flipping resulting image vertically (as is done for normal rendering)
				setViewPort(w,h,false);

				while (!renderdata->rendercalls.empty())
				{
					RenderDisplayObjectToBitmapContainer& container = renderdata->rendercalls.front();
					if (container.readpixels)
					{
						assert(bmc->nanoVGImageHandle>=0);
						engineData->exec_glBindTexture_GL_TEXTURE_2D(nanoVGGetTextureID(bmc->nanoVGImageHandle,engineData));
#if defined(ENABLE_GLES2) || defined(ENABLE_GLES3)
						uint32_t fbo = engineData->exec_glGenFramebuffer();
						engineData->exec_glBindFramebuffer_GL_FRAMEBUFFER(fbo);
						engineData->exec_glFramebufferTexture2D_GL_FRAMEBUFFER(nanoVGGetTextureID(bmc->nanoVGImageHandle,engineData));
						engineData->exec_glReadPixels_GL_BGRA(bmc->getWidth(), bmc->getHeight(), bmc->getOriginalData());
						engineData->exec_glBindFramebuffer_GL_FRAMEBUFFER(0);
						engineData->exec_glDeleteFramebuffers(1, &fbo);
#else
						engineData->exec_glGetTexImage_GL_TEXTURE_2D(bmc->getOriginalData());
#endif
						renderdata->rendercalls.pop();
						continue;
					}

					int nanoVGoriginalImage = -1;
					int nanoVGnewImage=-1;
					if (container.needscopy)
					{
						// the texture to render to is used during rendering, so we create a new texture
						// and delete the old one at the end
						nanoVGoriginalImage = bmc->nanoVGImageHandle;
						if (wasmodifiedTexture)
						{
							// TODO avoid copying the texture from gpu to main memory
							engineData->exec_glBindTexture_GL_TEXTURE_2D(nanoVGGetTextureID(bmc->nanoVGImageHandle,engineData));
#if defined(ENABLE_GLES2) || defined(ENABLE_GLES3)
							uint32_t fbo = engineData->exec_glGenFramebuffer();
							engineData->exec_glBindFramebuffer_GL_FRAMEBUFFER(fbo);
							engineData->exec_glFramebufferTexture2D_GL_FRAMEBUFFER(nanoVGGetTextureID(bmc->nanoVGImageHandle,engineData));
							engineData->exec_glReadPixels_GL_BGRA(bmc->getWidth(), bmc->getHeight(), bmc->getOriginalData());
							engineData->exec_glBindFramebuffer_GL_FRAMEBUFFER(bmframebuffer);
							engineData->exec_glDeleteFramebuffers(1, &fbo);
#else
							engineData->exec_glGetTexImage_GL_TEXTURE_2D(bmc->getOriginalData());
#endif
							wasmodifiedTexture=false;
						}
						bmc->nanoVGImageHandle = nanoVGnewImage = nanoVGCreateImageFromData(w,h,bmc->getOriginalData(),engineData);
						assert(nanoVGnewImage>=0);
					}
					uint32_t highqualitytexture=bmTextureID;
					int highqualitywidth=w;
					int highqualityheight=h;
					float realquality = 1.0;
					switch (container.qualityfactor)
					{
						case 2:
							realquality = 1.5;
							if (float(w)*realquality > engineData->maxTextureSize
								|| float(h)*realquality > engineData->maxTextureSize)
								realquality=1.0;
							break;
						case 4:
							realquality = 2.0;
							if (float(w)*realquality > engineData->maxTextureSize
								|| float(h)*realquality > engineData->maxTextureSize)
								realquality=1.5;
							if (float(w)*realquality > engineData->maxTextureSize
								|| float(h)*realquality > engineData->maxTextureSize)
								realquality=1.0;
							break;
						default:
							realquality=1.0;
							break;
					}
					highqualitywidth=float(w)*realquality;
					highqualityheight=float(h)*realquality;

					if (realquality>1.0)
					{
						// TODO use MSAA for high quality rendering, if extension is available
						engineData->exec_glGenTextures(1,&highqualitytexture);
						engineData->exec_glBindTexture_GL_TEXTURE_2D(highqualitytexture);
						engineData->exec_glTexImage2D_GL_TEXTURE_2D_GL_UNSIGNED_BYTE(0, highqualitywidth,highqualityheight, 0, nullptr,true);
						engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MIN_FILTER_GL_NEAREST();
						engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MAG_FILTER_GL_NEAREST();
						setViewPort(highqualitywidth,highqualityheight,false);
						if (engineData->supportPackedDepthStencil)
							engineData->exec_glRenderbufferStorage_GL_RENDERBUFFER_GL_DEPTH_STENCIL(highqualitywidth,highqualityheight);
						else
							engineData->exec_glRenderbufferStorage_GL_RENDERBUFFER_GL_STENCIL_INDEX8(highqualitywidth,highqualityheight);
					}
					engineData->exec_glFramebufferTexture2D_GL_FRAMEBUFFER(highqualitytexture);
					engineData->exec_glClear(CLEARMASK::STENCIL);
					if (container.hasClipRect)
					{
						engineData->exec_glScissor(float(container.clipRect.Xmin)*realquality,
												   float(container.clipRect.Ymin)*realquality,
												   float(container.clipRect.Xmax-container.clipRect.Xmin)*realquality,
												   float(container.clipRect.Ymax-container.clipRect.Ymin)*realquality
												   );
					}
					if (container.needsfill)
					{
						bmc->setNeedsClear(false);
						engineData->exec_glClearColor(
							container.backgroundcolor.rf(),
							container.backgroundcolor.gf(),
							container.backgroundcolor.bf(),
							container.backgroundcolor.af()
							);
						engineData->exec_glClear(CLEARMASK::COLOR);
					}
					bmc->setModifiedData(false);
					bmc->setModifiedTexture(true);
					if (container.cachedsurface)
					{
						// render DisplayObject to texture
						MATRIX m;
						m = container.initialMatrix;
						m.scale(realquality,realquality);
						if (container.needsclear || realquality>1.0)
						{
							engineData->exec_glClearColor(0,0,0,0);
							engineData->exec_glClear(CLEARMASK::COLOR);
						}
						container.cachedsurface->Render(m_sys,*this,&m,&container);
					}
					engineData->exec_glDisable_GL_SCISSOR_TEST();
					if (realquality>1.0)
					{
						if (engineData->supportPackedDepthStencil)
							engineData->exec_glRenderbufferStorage_GL_RENDERBUFFER_GL_DEPTH_STENCIL(w,h);
						else
							engineData->exec_glRenderbufferStorage_GL_RENDERBUFFER_GL_STENCIL_INDEX8(w,h);
						engineData->exec_glFramebufferTexture2D_GL_FRAMEBUFFER(bmTextureID);
						setupRenderingState(1.0,ColorTransformBase(),BLENDMODE_NORMAL);
						setViewPort(w,h,false);
						setModelView(MATRIX());
						renderTextureToFrameBuffer
							(
								highqualitytexture,
								w,
								h,
								nullptr,
								nullptr,
								nullptr,
								true,
								false,
								container.smoothing
								);
					}
					resetCurrentFrameBuffer();

					if (nanoVGnewImage >= 0)
					{
						// set bitmapcontainer texture to new resulting texture and delete original
						assert(nanoVGoriginalImage>=0);
						bmc->nanoVGImageHandle=nanoVGoriginalImage ;
						nanoVGDeleteImage(nanoVGnewImage,engineData);
					}
					renderdata->rendercalls.pop();
				}
				RELEASE_WRITE(renderdata->hasRenderCalls,false);
				// reset everything for normal rendering
				baseFramebuffer=0;
				baseRenderbuffer=0;
				flipvertical=true;
				resetCurrentFrameBuffer();
				resetViewPort();
				engineData->exec_glActiveTexture_GL_TEXTURE0(SAMPLEPOSITION::SAMPLEPOS_STANDARD);

				// cleanup
				engineData->exec_glDeleteFramebuffers(1,&bmframebuffer);
				engineData->exec_glDeleteRenderbuffers(1,&bmrenderbuffer);

				// destroy temporary bitmaps used for rendering
				renderdata->mutexRenderCallBitmaps.lock();
				while (!renderdata->rendercallBitmaps.empty())
				{
					renderdata->rendercallBitmaps.front()->resetRenderCall();
					renderdata->rendercallBitmaps.pop_front();
				}
				renderdata->mutexRenderCallBitmaps.unlock();
				if (renderdata->needswait)
				{
					// signal to waiting worker thread that rendering is complete
					bmc->renderevent.signal();
					renderdata->needswait=false;
				}
				bmc->decRef();
				containerlist.pop();
			}
			bitmapContainerToRenderTo.pop();
		}
		if (wait)
			mutexRenderToBitmapContainer.unlock();
		else
			refreshNeeded=true;
	}
	if(USUALLY_FALSE(m_sys->isOnError()))
	{
		renderErrorPage(this, m_sys->standalone);
	}
	else
	{
		if (m_sys->stage->renderStage3D())
		{
			// stage3d rendering is always needed, so we ignore canrender
			coreRendering();
			engineData->exec_glFlush();
		}
		else
		{
			if(!canrender)
			{
				// there are still drawjobs pending, so we don't render the stage
				if (inSettings)
				{
					renderSettingsPage();
					engineData->DoSwapBuffers();
				}
				if (screenshotneeded)
					generateScreenshot();
				if (comparisonneeded)
					compareCurrentRenderState();
				renderNeeded=false;
				return true;
			}
			if(!m_sys->isOnError())
			{
				coreRendering();
				//Call glFlush to offload work on the GPU
				engineData->exec_glFlush();
			}
		}
	}
	if (inSettings)
		renderSettingsPage();
	if (screenshotneeded)
		generateScreenshot();
	if (comparisonneeded)
		compareCurrentRenderState();

	engineData->DoSwapBuffers();

	if (Log::getLevel() >= LOG_INFO)
	{
		uint64_t time_d=compat_msectiming();

		uint64_t diff = time_d-time_s;
		if(diff>1000) /* one second elapsed */
		{
			time_s=time_d;
			LOG(LOG_INFO,"FPS: " << dec << frameCount<<" "<<(getVm(m_sys) ? getVm(m_sys)->getEventQueueSize() : 0));
			frameCount=0;
			secsCount++;
		}
		else
			frameCount++;
	}

	if (profile && chronometer)
		profile->accountTime(chronometer->checkpoint());
	renderNeeded=false;
	return true;
}
void RenderThread::set_canrender(bool b)
{
	Locker l(mutexRendering);
	canrender = b;
}
extern int nanoVGdefaultFontID;
void RenderThread::renderSettingsPage()
{
	int width=210;
	int height=136;
	Vector2 mousepos = m_sys->getInputThread()->getMousePos();
	int startposx = (windowWidth-width)/2;
	int startposy = (windowHeight-height)/2;

	float bordercolor = 0.3;
	float backgroundcolor = 0.7;
	float buttonbackgroundcolor = 0.9;
	float selectedbackgroundcolor = 0.5;
	float textcolor = 0.0;

	NVGcontext* nvgctxt = m_sys->getEngineData()->nvgcontext;
	if (nvgctxt)
	{
		float w = currentframebufferWidth;
		float h = currentframebufferHeight;
		nvgResetTransform(nvgctxt);
		nvgBeginFrame(nvgctxt, w, h, 1.0);
		nvgTranslate(nvgctxt,startposx,startposy);
		NVGcolor fillcolor = nvgRGBAf(backgroundcolor, backgroundcolor,backgroundcolor,1.0);
		NVGcolor strokecolor = nvgRGBAf(bordercolor, bordercolor,bordercolor,1.0);
		NVGcolor selectedfillcolor = nvgRGBAf(selectedbackgroundcolor, selectedbackgroundcolor,selectedbackgroundcolor,1.0);
		NVGcolor buttonbgcolor = nvgRGBAf(buttonbackgroundcolor, buttonbackgroundcolor,buttonbackgroundcolor,1.0);
		NVGcolor textdrawcolor = nvgRGBAf(textcolor, textcolor,textcolor,1.0);
		nvgFontFaceId(nvgctxt,nanoVGdefaultFontID);
		nvgFontSize(nvgctxt,12);

		nvgFillColor(nvgctxt,fillcolor);
		nvgBeginPath(nvgctxt);
		nvgMoveTo(nvgctxt,0,0);
		nvgLineTo(nvgctxt,width,0);
		nvgLineTo(nvgctxt,width,height);
		nvgLineTo(nvgctxt,0,height);
		nvgLineTo(nvgctxt,0,0);
		nvgFill(nvgctxt);
		nvgClosePath(nvgctxt);

		nvgStrokeColor(nvgctxt,strokecolor);
		nvgStrokeWidth(nvgctxt,2);
		nvgBeginPath(nvgctxt);
		nvgMoveTo(nvgctxt,0,0);
		nvgLineTo(nvgctxt,width,0);
		nvgLineTo(nvgctxt,width,height);
		nvgLineTo(nvgctxt,0,height);
		nvgLineTo(nvgctxt,0,0);
		nvgStroke(nvgctxt);
		nvgClosePath(nvgctxt);


		// close button
		int buttonwidth=50;
		int buttonheight=20;
		if (mousepos.x > startposx + (width-buttonwidth-10) && mousepos.x < startposx +(width-10) &&
			mousepos.y > startposy + (height-buttonheight-15) && mousepos.y < startposy +(height-15))
		{
			if (m_sys->getInputThread()->getLeftButtonPressed())
			{
				inSettings=false;
			}
			nvgFillColor(nvgctxt,selectedfillcolor);
		}
		else
			nvgFillColor(nvgctxt,buttonbgcolor);
		nvgBeginPath(nvgctxt);
		nvgMoveTo(nvgctxt,width-buttonwidth-10,height-15);
		nvgLineTo(nvgctxt,width-10,height-15);
		nvgLineTo(nvgctxt,width-10,height-buttonheight-15);
		nvgLineTo(nvgctxt,width-buttonwidth-10,height-buttonheight-15);
		nvgLineTo(nvgctxt,width-buttonwidth-10,height-15);
		nvgFill(nvgctxt);
		nvgStroke(nvgctxt);
		nvgClosePath(nvgctxt);
		nvgStrokeWidth(nvgctxt,1);
		nvgFillColor(nvgctxt,textdrawcolor);
		nvgTextAlign(nvgctxt,NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
		nvgTextBox(nvgctxt,width-buttonwidth-10,height-15-6,buttonwidth,"close",nullptr);

		// local storage checkbox
		int checkboxwidth=20;
		int checkboxheight=20;
		if (mousepos.x > startposx + (width-checkboxwidth-10) && mousepos.x < startposx +(width-10) &&
			mousepos.y > startposy + 10 && mousepos.y < startposy +checkboxheight+10)
		{
			if (m_sys->getInputThread()->getLeftButtonPressed())
			{
				m_sys->setLocalStorageAllowed(!m_sys->localStorageAllowed());
			}
		}
		nvgStrokeColor(nvgctxt,strokecolor);
		nvgStrokeWidth(nvgctxt,2);
		nvgBeginPath(nvgctxt);
		nvgMoveTo(nvgctxt,width-checkboxwidth-10,checkboxheight+10);
		nvgLineTo(nvgctxt,width-10,checkboxheight+10);
		nvgLineTo(nvgctxt,width-10,10);
		nvgLineTo(nvgctxt,width-checkboxwidth-10,10);
		nvgLineTo(nvgctxt,width-checkboxwidth-10,checkboxheight+10);
		nvgStroke(nvgctxt);
		nvgClosePath(nvgctxt);

		if (m_sys->localStorageAllowed())
		{
			nvgStrokeColor(nvgctxt,nvgRGBAf(0, 1,0,1.0));
			nvgStrokeWidth(nvgctxt,5);
			nvgBeginPath(nvgctxt);
			nvgMoveTo(nvgctxt,width-checkboxwidth-12,checkboxheight/2+10);
			nvgLineTo(nvgctxt,width-checkboxwidth-5,checkboxheight+10);
			nvgLineTo(nvgctxt,width-10,8);
			nvgStroke(nvgctxt);
			nvgClosePath(nvgctxt);
		}
		nvgStrokeWidth(nvgctxt,1);
		nvgFillColor(nvgctxt,textdrawcolor);
		nvgTextAlign(nvgctxt,NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
		nvgTextBox(nvgctxt,10,25,width,"allow local storage",nullptr);

		nvgEndFrame(nvgctxt);

		engineData->exec_glActiveTexture_GL_TEXTURE0(SAMPLEPOSITION::SAMPLEPOS_STANDARD);
		engineData->exec_glBlendFunc(BLEND_ONE,BLEND_ONE_MINUS_SRC_ALPHA);
		engineData->exec_glUseProgram(gpu_program);
	}
	engineData->exec_glEnable_GL_STENCIL_TEST();
	engineData->exec_glStencilMask(0x7f);
	engineData->exec_glStencilFunc(DEPTHSTENCIL_FUNCTION::DEPTHSTENCIL_EQUAL,0x80,0x80);
}

void RenderThread::resetViewPort()
{
	engineData->exec_glViewport(0,0,windowWidth,windowHeight);
	currentframebufferWidth=windowWidth;
	currentframebufferHeight=windowHeight;
	lsglLoadIdentity();
	lsglOrtho(0,windowWidth,0,windowHeight,-100,0);
	//scaleY is negated to adapt the flash and gl coordinates system
	//An additional translation is added for the same reason
	lsglTranslatef(offsetX,windowHeight-offsetY,0);
	lsglScalef(1.0,-1.0,1);
	setMatrixUniform(LSGL_PROJECTION);
	lsglLoadIdentity();
	lsglScalef(1.0,-1.0,1);
	lsglTranslatef(-offsetX,(windowHeight-offsetY)*(-1.0f),0);
	setMatrixUniform(LSGL_MODELVIEW);
}
void RenderThread::setViewPort(uint32_t w, uint32_t h, bool flip)
{
	engineData->exec_glViewport(0,0,w,h);
	currentframebufferWidth=w;
	currentframebufferHeight=h;
	if (flip)
	{
		lsglLoadIdentity();
		lsglOrtho(0,w,0,h,-100,0);
		//scaleY is negated to adapt the flash and gl coordinates system
		//An additional translation is added for the same reason
		lsglTranslatef(0,h,0);
		lsglScalef(1.0,-1.0,1);
		setMatrixUniform(LSGL_PROJECTION);
		lsglLoadIdentity();
		lsglScalef(1.0,-1.0,1);
		lsglTranslatef(0,h*(-1.0f),0);
		setMatrixUniform(LSGL_MODELVIEW);
	}
	else
	{
		lsglLoadIdentity();
		lsglOrtho(0,w,0,h,-100,0);
		lsglTranslatef(0,0,0);
		lsglScalef(1.0,1.0,1);
		setMatrixUniform(LSGL_PROJECTION);
		lsglLoadIdentity();
		lsglScalef(1.0,1.0,1);
		lsglTranslatef(0,h*(1.0f),0);
		setMatrixUniform(LSGL_MODELVIEW);
	}
}
void RenderThread::setModelView(const MATRIX& matrix)
{
	float fmatrix[16];
	matrix.get4DMatrix(fmatrix);
	lsglLoadMatrixf(fmatrix);
	setMatrixUniform(LSGL_MODELVIEW);
}

void RenderThread::renderTextureToFrameBuffer
(
	uint32_t filterTextureID,
	uint32_t w,
	uint32_t h,
	float* filterdata,
	float* gradientColors,
	float* gradientStops,
	bool isFirstFilter,
	bool flippedvertical,
	bool smoothing,
	bool clearstate,
	bool renderstage3d,
	RECT* scalingGrid,
	RectF* originalbounds
)
{
	if (filterdata)
	{
		// last values of filterdata are always width and height
		filterdata[FILTERDATA_MAXSIZE-2]=w;
		filterdata[FILTERDATA_MAXSIZE-1]=h;
		engineData->exec_glUniform1fv(filterdataUniform, FILTERDATA_MAXSIZE, filterdata);
	}
	else
	{
		float empty=0;
		engineData->exec_glUniform1fv(filterdataUniform, 1, &empty);
	}
	if (gradientColors != nullptr)
	{
		engineData->exec_glUniform4fv
		(
			gradientColorsUniform,
			MAX_FILTER_GRADIENTS,
			gradientColors
		);
	}
	if (gradientStops != nullptr)
	{
		engineData->exec_glUniform1fv
		(
			gradientStopsUniform,
			MAX_FILTER_GRADIENTS,
			gradientStops
		);
	}

	if (clearstate)
	{
		engineData->exec_glUniform1f(blendModeUniform, AS_BLENDMODE::BLENDMODE_NORMAL);
		engineData->exec_glUniform1f(alphaUniform, 1.0);
		engineData->exec_glUniform4f(colortransMultiplyUniform, 1.0,1.0,1.0,1.0);
		engineData->exec_glUniform4f(colortransAddUniform, 0.0,0.0,0.0,0.0);
	}
	engineData->exec_glUniform1f(yuvUniform, 0);
	engineData->exec_glUniform1f(renderStage3DUniform,renderstage3d ? 1.0 : 0.0);
	engineData->exec_glUniform1f(directUniform, 0.0);
	engineData->exec_glUniform1f(isFirstFilterUniform, (float)isFirstFilter);
	if (scalingGrid)
	{
		assert(originalbounds);
		float xmin = float(scalingGrid->Xmin)*scaleX;
		float ymin = float(scalingGrid->Ymin)*scaleY;
		float xmax = float(scalingGrid->Xmax)*scaleX;
		float ymax = float(scalingGrid->Ymax)*scaleY;
		float origwidth = originalbounds->size().x*scaleX/TWIPS_FACTOR;
		float origheight = originalbounds->size().y*scaleX/TWIPS_FACTOR;
		engineData->exec_glUniform4f(slice9sourceborderUniform
									 ,xmin/origwidth
									 ,ymin/origheight
									 ,xmax/origwidth
									 ,ymax/origheight
									 );
		engineData->exec_glUniform4f(slice9targetborderUniform
									 ,xmin/float(w)
									 ,ymin/float(h)
									 ,xmax/float(w)
									 ,ymax/float(h)
									 );
	}
	else
	{
		engineData->exec_glUniform4f(slice9sourceborderUniform,0.0f,0.0f,0.0f,0.0f);
		engineData->exec_glUniform4f(slice9targetborderUniform,0.0f,0.0f,0.0f,0.0f);
	}
	engineData->exec_glActiveTexture_GL_TEXTURE0(SAMPLEPOSITION::SAMPLEPOS_STANDARD);
	engineData->exec_glBindTexture_GL_TEXTURE_2D(filterTextureID);
	if (smoothing)
	{
		engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MIN_FILTER_GL_LINEAR();
		engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MAG_FILTER_GL_LINEAR();
	}
	else
	{
		engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MIN_FILTER_GL_NEAREST();
		engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MAG_FILTER_GL_NEAREST();
	}
	float vertex_coords[] = {0,0, float(w),0, 0,float(h), float(w),float(h)};
	float vertex_coords_flipped[] = {0,float(h), float(w),float(h), 0,0, float(w),0};
	float texture_coords[] = {0,0, 1,0, 0,1, 1,1};
	engineData->exec_glVertexAttribPointer(VERTEX_ATTRIB, 0, flippedvertical ? vertex_coords_flipped : vertex_coords,FLOAT_2);
	engineData->exec_glVertexAttribPointer(TEXCOORD_ATTRIB, 0, texture_coords,FLOAT_2);
	engineData->exec_glEnableVertexAttribArray(VERTEX_ATTRIB);
	engineData->exec_glEnableVertexAttribArray(TEXCOORD_ATTRIB);
	engineData->exec_glDrawArrays_GL_TRIANGLE_STRIP(0, 4);
	engineData->exec_glDisableVertexAttribArray(VERTEX_ATTRIB);
	engineData->exec_glDisableVertexAttribArray(TEXCOORD_ATTRIB);
	engineData->exec_glBindTexture_GL_TEXTURE_2D(0);
}
void RenderThread::generateScreenshot()
{
	char* buf = new char[windowWidth*windowHeight*3];
	if (!buf)
	{
		LOG(LOG_ERROR,"generating screenshot memory failed");
		return;
	}
	engineData->exec_glReadPixels(windowWidth, windowHeight, buf);

	Path p = FileSystem::tempDirPath();
	p /= "lightsparkXXXXXX.bmp";
	std::string tmpname = p.getNativeStr();
	char* name_used = LS_STACKALLOC(char,tmpname.length()+1);
	strncpy(name_used, tmpname.c_str(), tmpname.length());
	name_used[tmpname.length()] = '\0';
#ifdef _WIN32
	name_used[tmpname.length()-4] = '\0';
	int fd = mkstemp(name_used);
	name_used[tmpname.length()-4] = '.';
#else
	int fd = mkstemps(name_used,4);
#endif
	if(fd == -1)
	{
		LOG(LOG_ERROR,"generating screenshot file failed");
		return;
	}

	unsigned char bmp_file_header[14] = { 'B', 'M', 0, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, };
	unsigned char bmp_info_header[40] = { 40, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 24, 0, };
	size_t size = 54 + windowWidth * windowHeight * 3;

	bmp_file_header[2] = (size)&0xff;
	bmp_file_header[3] = (size >> 8);
	bmp_file_header[4] = (size >> 16);
	bmp_file_header[5] = (size >> 24);

	bmp_info_header[4] = (windowWidth)&0xff;
	bmp_info_header[5] = (windowWidth >> 8)&0xff;
	bmp_info_header[6] = (windowWidth >> 16)&0xff;
	bmp_info_header[7] = (windowWidth >> 24)&0xff;

	bmp_info_header[8] = (windowHeight)&0xff;
	bmp_info_header[9] = (windowHeight >> 8)&0xff;
	bmp_info_header[10] = (windowHeight >> 16)&0xff;
	bmp_info_header[11] = (windowHeight >> 24)&0xff;

	if (write(fd,bmp_file_header,14)<0)
		LOG(LOG_INFO,"screenshot header write error");
	if (write(fd,bmp_info_header,40)<0)
		LOG(LOG_INFO,"screenshot header write error");
	if (write(fd,buf,windowWidth * windowHeight * 3)<0)
		LOG(LOG_INFO,"screenshot write error");
	close(fd);
	delete[] buf;
	LOG(LOG_INFO,"screenshot generated:"<<name_used);
	screenshotneeded=false;
}
tiny_string RenderThread::compareToPNG(const tiny_string& pngfile, int tolerance)
{
	// wait until last rendering is completed
	while (renderNeeded)
		compat_msleep(10);
	pngfilepathforcomparison=pngfile;
	pngcomparisontolerance=tolerance;
	comparisonneeded = true;
	event.signal();
	while (comparisonneeded)
		compat_msleep(10);
	return pngcomparisonresult;
}
bool RenderThread::compareWithTolerance(uint8_t a, uint8_t e)
{
	if (a > e)
		return (a-e) <= pngcomparisontolerance;
	else
		return (e-a) <= pngcomparisontolerance;
}

void RenderThread::compareCurrentRenderState()
{
	uint8_t buf[windowWidth*windowHeight*4];
	engineData->exec_glReadPixels_GL_BGRA(windowWidth,windowHeight,buf);

	std::ifstream stream(pngfilepathforcomparison);
	BitmapContainer bmc(nullptr);
	bmc.fromPNG(stream);
	pngcomparisonresult="";
	for (uint32_t y = 0; y < windowHeight; y++)
	{
		for (uint32_t x = 0; x < windowWidth; x++)
		{
			// pixels from framebuffer are upside down
			uint32_t actual = *(uint32_t*)(&buf[((windowHeight-1-y)*windowWidth+x)*4]);
			uint32_t expected = *(uint32_t*)(&bmc.getData()[(y*windowWidth+x)*4]);
			uint8_t* a=(uint8_t*)&actual;
			uint8_t* e=(uint8_t*)&expected;
			if (compareWithTolerance(a[0],e[0])
				&& compareWithTolerance(a[1],e[1])
				&& compareWithTolerance(a[2],e[2])
				&& compareWithTolerance(a[3],e[3])
				)
				continue;
			char ret[1000];
			sprintf(ret,"colors do not match at %i/%i (expected:%08x actual:%08x)",x,y,expected,actual);
			pngcomparisonresult=ret;
			break;
		}
		if (!pngcomparisonresult.empty())
			break;
	}
	comparisonneeded=false;
}

void RenderThread::addRefreshableSurface(IDrawable* d, DisplayObject* o)
{
	Locker l(mutexRefreshSurfaces);
	RefreshableSurface s;
	o->incRef();
	o->addStoredMember();
	s.displayobject = o;
	s.drawable = d;
	surfacesToRefresh.push_back(s);
}

void RenderThread::signalSurfaceRefresh()
{
	Locker l(mutexRefreshSurfaces);
	if (!surfacesToRefresh.empty())
	{
		refreshNeeded=true;
		event.signal();
	}
}

void RenderThread::deinit()
{
	engineData->exec_glDisable_GL_TEXTURE_2D();
	commonGLDeinit();
	engineData->DeinitOpenGL();
}

bool RenderThread::loadShaderPrograms()
{
	//Create render program
	uint32_t f = engineData->exec_glCreateShader_GL_FRAGMENT_SHADER();

	// directly include shader source to avoid filesystem access
	const char *fs =
#include "lightspark.frag"
;
	engineData->exec_glShaderSource(f, 1, &fs,nullptr);
	uint32_t g = engineData->exec_glCreateShader_GL_VERTEX_SHADER();

	bool ret=true;
	char str[1024];
	int a;
	int stat;
	engineData->exec_glCompileShader(f);
	engineData->exec_glGetShaderInfoLog(f,1024,&a,str);
	LOG(LOG_INFO,"Fragment shader compilation " << str);
	engineData->exec_glGetShaderiv_GL_COMPILE_STATUS(f, &stat);
	if (!stat)
	{
		throw RunTimeException("Could not compile fragment shader");
	}

	// directly include shader source to avoid filesystem access
	const char *fs2 =
#include "lightspark.vert"
;
	engineData->exec_glShaderSource(g, 1, &fs2,nullptr);

	engineData->exec_glGetShaderInfoLog(g,1024,&a,str);
	LOG(LOG_INFO,"Vertex shader compilation " << str);

	engineData->exec_glCompileShader(g);
	engineData->exec_glGetShaderiv_GL_COMPILE_STATUS(g, &stat);
	if (!stat)
	{
		throw RunTimeException("Could not compile vertex shader");
	}

	gpu_program = engineData->exec_glCreateProgram();
	engineData->exec_glBindAttribLocation(gpu_program, VERTEX_ATTRIB, "ls_Vertex");
	engineData->exec_glBindAttribLocation(gpu_program, COLOR_ATTRIB, "ls_Color");
	engineData->exec_glBindAttribLocation(gpu_program, TEXCOORD_ATTRIB, "ls_TexCoord");
	engineData->exec_glAttachShader(gpu_program,f);
	engineData->exec_glAttachShader(gpu_program,g);

	engineData->exec_glLinkProgram(gpu_program);

	engineData->exec_glGetProgramiv_GL_LINK_STATUS(gpu_program,&a);
	if(!a)
	{
		ret=false;
		return ret;
	}

	assert(ret);
	return true;
}

void RenderThread::commonGLDeinit()
{
	engineData->exec_glBindFramebuffer_GL_FRAMEBUFFER(0);
	engineData->exec_glFrontFace(false);
	for(uint32_t i=0;i<largeTextures.size();i++)
	{
		engineData->exec_glDeleteTextures(1,&largeTextures[i].id);
		delete[] largeTextures[i].bitmap;
	}
#ifdef ENABLE_CAIRO
	engineData->exec_glDeleteTextures(1, &cairoTextureID);
#endif
}

void RenderThread::commonGLInit()
{
	//Load shaders
	loadShaderPrograms();
	engineData->driverInfoString = engineData->getGLDriverInfo();
	LOG(LOG_INFO,"graphics driver:"<<engineData->driverInfoString);
	// TODO set context3dPRofile based on available openGL driver / hardware capabilities?
	engineData->context3dProfile = m_sys->getUniqueStringId("baseline");
	engineData->getGlCompressedTextureFormats();

	engineData->exec_glBlendFunc(BLEND_ONE,BLEND_ONE_MINUS_SRC_ALPHA);
	engineData->exec_glEnable_GL_BLEND();

	engineData->exec_glActiveTexture_GL_TEXTURE0(SAMPLEPOSITION::SAMPLEPOS_STANDARD);
	//Viewport setup is left for GLResize

	//Get the maximum allowed texture size, up to 8192
	engineData->exec_glGetIntegerv_GL_MAX_TEXTURE_SIZE(&engineData->maxTextureSize);
	assert(engineData->maxTextureSize>0);
	largeTextureSize=min(engineData->maxTextureSize,8192);

	//Set uniforms
	engineData->exec_glUseProgram(gpu_program);
	int tex=engineData->exec_glGetUniformLocation(gpu_program,"g_tex_standard");
	if(tex!=-1)
		engineData->exec_glUniform1i(tex,SAMPLEPOSITION::SAMPLEPOS_STANDARD);

	// uniform for textures used for blending
	tex=engineData->exec_glGetUniformLocation(gpu_program,"g_tex_blend");
	if(tex!=-1)
		engineData->exec_glUniform1i(tex,SAMPLEPOSITION::SAMPLEPOS_BLEND);

	// uniform for textures used for filtering
	tex=engineData->exec_glGetUniformLocation(gpu_program,"g_tex_filter1");
	if(tex!=-1)
		engineData->exec_glUniform1i(tex,SAMPLEPOSITION::SAMPLEPOS_FILTER);
	tex=engineData->exec_glGetUniformLocation(gpu_program,"g_tex_filter2");
	if(tex!=-1)
		engineData->exec_glUniform1i(tex,SAMPLEPOSITION::SAMPLEPOS_FILTER_DST);

	//The uniform that enables YUV->RGB transform on the texels (needed for video)
	yuvUniform =engineData->exec_glGetUniformLocation(gpu_program,"yuv");
	//The uniform that tells the alpha value multiplied to the alpha of every pixel
	alphaUniform =engineData->exec_glGetUniformLocation(gpu_program,"alpha");
	//The uniform that tells to draw directly using the selected color
	directUniform =engineData->exec_glGetUniformLocation(gpu_program,"direct");
	//The uniform that indicates if the object to be rendered is ca mask (1) or not (0)
	maskUniform =engineData->exec_glGetUniformLocation(gpu_program,"mask");
	//The uniform that indicates if this is the first filter (1), or not (0)
	isFirstFilterUniform =engineData->exec_glGetUniformLocation(gpu_program,"isFirstFilter");
	//The uniform that indicates if we are rendering the result of stage3D (1) or not (0)
	renderStage3DUniform =engineData->exec_glGetUniformLocation(gpu_program,"renderStage3D");
	//The uniform that contains the coordinate matrix
	projectionMatrixUniform =engineData->exec_glGetUniformLocation(gpu_program,"ls_ProjectionMatrix");
	modelviewMatrixUniform =engineData->exec_glGetUniformLocation(gpu_program,"ls_ModelViewMatrix");

	colortransMultiplyUniform=engineData->exec_glGetUniformLocation(gpu_program,"colorTransformMultiply");
	colortransAddUniform=engineData->exec_glGetUniformLocation(gpu_program,"colorTransformAdd");
	directColorUniform=engineData->exec_glGetUniformLocation(gpu_program,"directColor");
	blendModeUniform=engineData->exec_glGetUniformLocation(gpu_program,"blendMode");
	slice9sourceborderUniform=engineData->exec_glGetUniformLocation(gpu_program,"slice9sourceborder");
	slice9targetborderUniform=engineData->exec_glGetUniformLocation(gpu_program,"slice9targetborder");
	filterdataUniform = engineData->exec_glGetUniformLocation(gpu_program,"filterdata");
	gradientColorsUniform = engineData->exec_glGetUniformLocation(gpu_program,"gradientColors");
	gradientStopsUniform = engineData->exec_glGetUniformLocation(gpu_program,"gradientStops");

	//Texturing must be enabled otherwise no tex coord will be sent to the shaders
	engineData->exec_glEnable_GL_TEXTURE_2D();

#ifdef ENABLE_CAIRO
	engineData->exec_glGenTextures(1, &cairoTextureID);
#endif
	if(handleGLErrors())
	{
		LOG(LOG_ERROR,"GL errors during initialization");
	}
}

void RenderThread::commonGLResize()
{
	m_sys->stageCoordinateMapping(windowWidth, windowHeight, offsetX, offsetY, scaleX, scaleY);
	engineData->exec_glViewport(0,0,windowWidth,windowHeight);
	//Clear the back buffer
	RGB bg=m_sys->mainClip->getBackground();
	engineData->exec_glClearColor(bg.Red/255.0F,bg.Green/255.0F,bg.Blue/255.0F,1);
	engineData->exec_glClear(CLEARMASK(CLEARMASK::COLOR|CLEARMASK::DEPTH|CLEARMASK::STENCIL));

#ifdef ENABLE_CAIRO
	if (cairoTextureContext)
	{
		cairo_destroy(cairoTextureContext);
		cairoTextureContext=nullptr;
	}
#endif
	lsglLoadIdentity();
	lsglOrtho(0,windowWidth,0,windowHeight,-100,0);
	//scaleY is negated to adapt the flash and gl coordinates system
	//An additional translation is added for the same reason
	lsglTranslatef(offsetX,windowHeight-offsetY,0);
	lsglScalef(1.0,-1.0,1);
	setMatrixUniform(LSGL_PROJECTION);

	engineData->exec_glDisable_GL_DEPTH_TEST();
	engineData->exec_glDisable_GL_STENCIL_TEST();

	engineData->exec_glBindFramebuffer_GL_FRAMEBUFFER(0);
	engineData->exec_glActiveTexture_GL_TEXTURE0(SAMPLEPOSITION::SAMPLEPOS_STANDARD);
	engineData->exec_glBindTexture_GL_TEXTURE_2D(0);
}

// TODO: Make this work with floats, instead of ints.
void RenderThread::requestResize(uint32_t w, uint32_t h, bool force)
{
	//We can skip the resize if the current size is correct
	//and there is no pending resize or if there is already a
	//pending resize with the correct size

	//This test is correct only if the order of operation where
	//the resize is handled does not change!
	if(!force &&
		((windowWidth==w && windowHeight==h && resizeNeeded==false) ||
		 (newWidth==w && newHeight==h)))
	{
		return;
	}
	if (w != UINT32_MAX)
		newWidth=w;
	else if (newWidth == 0)
		newWidth=windowWidth;
	if (h != UINT32_MAX)
		newHeight=h;
	else if (newHeight == 0)
		newHeight=windowHeight;
	resizeNeeded=true;
	if (m_sys->stage->getMainWindow() && (newWidth != m_sys->getEngineData()->old_width || newHeight != m_sys->getEngineData()->old_height))
	{
		Rectangle *rectBefore=Class<Rectangle>::getInstanceSNoArgs(m_sys->worker);
		rectBefore->x = m_sys->getEngineData()->old_x;
		rectBefore->y = m_sys->getEngineData()->old_y;
		rectBefore->width = m_sys->getEngineData()->old_width;
		rectBefore->height = m_sys->getEngineData()->old_height;
		Rectangle *rectAfter=Class<Rectangle>::getInstanceSNoArgs(m_sys->worker);
		rectAfter->x = m_sys->getEngineData()->x;
		rectAfter->y = m_sys->getEngineData()->y;
		rectAfter->width = newWidth;
		rectAfter->height = newHeight;
		getVm(m_sys)->addEvent(_MR(m_sys->stage->getMainWindow()),_MR(Class<NativeWindowBoundsEvent>::getInstanceS(m_sys->worker,"resizing",_MR(rectBefore),_MR(rectAfter))));
	}

	event.signal();
}

void RenderThread::requestResize(const Vector2f& size, bool force)
{
	requestResize(size.x, size.y, force);
}

#ifdef ENABLE_CAIRO
cairo_t* RenderThread::getCairoContext(int w, int h)
{
	if (!cairoTextureContext) {
		cairoTextureData = new uint8_t[w*h*4];
		cairoTextureSurface = cairo_image_surface_create_for_data(cairoTextureData, CAIRO_FORMAT_ARGB32, w, h, w*4);
		cairoTextureContext = cairo_create(cairoTextureSurface);

		cairo_select_font_face (cairoTextureContext, fontPath.c_str(), CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
		cairo_set_font_size(cairoTextureContext, 11);
	}
	return cairoTextureContext;
}

//Render strings using Cairo's 'toy' text API
void RenderThread::renderText(cairo_t *cr, const char *text, int x, int y)
{
	cairo_move_to(cr, x, y);
	cairo_save(cr);
	cairo_scale(cr, 1.0, -1.0);
	cairo_show_text(cr, text);
	cairo_restore(cr);
}
#endif
void RenderThread::waitRendering()
{
	Locker l(mutexRendering);
}

#ifdef ENABLE_CAIRO
//Send the texture drawn by Cairo to the GPU
void RenderThread::mapCairoTexture(int w, int h)
{
	engineData->exec_glEnable_GL_TEXTURE_2D();
	engineData->exec_glBindTexture_GL_TEXTURE_2D(cairoTextureID);

	engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MIN_FILTER_GL_LINEAR();
	engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MAG_FILTER_GL_LINEAR();
	engineData->exec_glTexImage2D_GL_TEXTURE_2D_GL_UNSIGNED_BYTE(0, w, h, 0, cairoTextureData,true);

	float vertex_coords[] = {0,0, float(w),0, 0,float(h), float(w),float(h)};
	float texture_coords[] = {0,0, 1,0, 0,1, 1,1};
	engineData->exec_glVertexAttribPointer(VERTEX_ATTRIB, 0, vertex_coords,FLOAT_2);
	engineData->exec_glVertexAttribPointer(TEXCOORD_ATTRIB, 0, texture_coords,FLOAT_2);
	engineData->exec_glEnableVertexAttribArray(VERTEX_ATTRIB);
	engineData->exec_glEnableVertexAttribArray(TEXCOORD_ATTRIB);
	engineData->exec_glDrawArrays_GL_TRIANGLE_STRIP(0, 4);
	engineData->exec_glDisableVertexAttribArray(VERTEX_ATTRIB);
	engineData->exec_glDisableVertexAttribArray(TEXCOORD_ATTRIB);
}
#endif

void RenderThread::plotProfilingData()
{
#ifdef ENABLE_CAIRO
	lsglLoadIdentity();
	lsglScalef(1.0f/scaleX,-1.0f/scaleY,1);
	lsglTranslatef(-offsetX,(windowHeight-offsetY)*(-1.0f),0);
	setMatrixUniform(LSGL_MODELVIEW);

	cairo_t *cr = getCairoContext(windowWidth, windowHeight);

	engineData->exec_glUniform1f(directUniform, 1);

	char frameBuf[20];
	snprintf(frameBuf,20,"Frame %u",m_sys->mainClip->state.FP);

	float vertex_coords[40];
	float color_coords[80];

	//Draw bars
	for (int i=0;i<9;i++)
	{
		vertex_coords[i*4] = 0;
		vertex_coords[i*4+1] = (i+1)*windowHeight/10;
		vertex_coords[i*4+2] = windowWidth;
		vertex_coords[i*4+3] = (i+1)*windowHeight/10;
	}
	for (int i=0;i<80;i++)
		color_coords[i] = 0.7;

	engineData->exec_glVertexAttribPointer(VERTEX_ATTRIB, 0, vertex_coords,FLOAT_2);
	engineData->exec_glVertexAttribPointer(COLOR_ATTRIB, 0, color_coords,FLOAT_4);
	engineData->exec_glEnableVertexAttribArray(VERTEX_ATTRIB);
	engineData->exec_glEnableVertexAttribArray(COLOR_ATTRIB);
	engineData->exec_glDrawArrays_GL_LINES(0, 20);
	engineData->exec_glDisableVertexAttribArray(VERTEX_ATTRIB);
	engineData->exec_glDisableVertexAttribArray(COLOR_ATTRIB);

	list<ThreadProfile*>::iterator it=m_sys->profilingData.begin();
	for(;it!=m_sys->profilingData.end();++it)
		(*it)->plot(1000000/m_sys->mainClip->applicationDomain->getFrameRate(),cr);
	engineData->exec_glUniform1f(directUniform, 0);
	engineData->exec_glUniform4f(colortransMultiplyUniform, 1.0,1.0,1.0,1.0);
	engineData->exec_glUniform4f(colortransAddUniform, 0.0,0.0,0.0,0.0);

	mapCairoTexture(windowWidth, windowHeight);

	//clear the surface
	cairo_save(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_restore(cr);
#endif
}

void RenderThread::drawDebugPoint(const Vector2f& pos)
{
#ifdef ENABLE_CAIRO
	lsglLoadIdentity();
	lsglScalef(1.0f,1.0f,1);
	lsglTranslatef(-offsetX,-offsetY,0);
	MATRIX mt;
	mt.scale(scaleX, scaleY);
	mt.translate(offsetX,offsetY);

	setMatrixUniform(LSGL_MODELVIEW);

	cairo_t *cr = getCairoContext(windowWidth, windowHeight);

	cairo_matrix_t m;
	cairo_get_matrix(cr, &m);

	cairo_matrix_t m2;
	m2.xx=mt.xx;
	m2.yx=mt.yx;
	m2.xy=mt.xy;
	m2.yy=mt.yy;
	m2.x0=mt.x0;
	m2.y0=mt.y0;
	cairo_set_matrix(cr, &m2);
	cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
	cairo_set_source_rgb(cr, 1, 0, 1);
	cairo_set_line_width(cr, 1);
	cairo_rectangle(cr, pos.x-2, pos.y-2, 4, 4);
	cairo_fill(cr);


	engineData->exec_glUniform1f(directUniform, 0);
	engineData->exec_glUniform1f(alphaUniform, 1);
	engineData->exec_glUniform4f(colortransMultiplyUniform, 1.0,1.0,1.0,1.0);
	engineData->exec_glUniform4f(colortransAddUniform, 0.0,0.0,0.0,0.0);
	mapCairoTexture(windowWidth, windowHeight);

	cairo_set_matrix(cr, &m);
	cairo_save(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_restore(cr);
#endif
}

void RenderThread::drawDebugLine(const Vector2f &a, const Vector2f &b)
{
#ifdef ENABLE_CAIRO
	//Locker l(mutexRendering);
	lsglLoadIdentity();
	lsglScalef(1.0f,1.0f,1);
	lsglTranslatef(-offsetX,-offsetY,0);
	MATRIX stageMatrix;
	stageMatrix.scale(scaleX, scaleY);
	stageMatrix.translate(offsetX,offsetY);

	setMatrixUniform(LSGL_MODELVIEW);

	cairo_t *cr = getCairoContext(windowWidth, windowHeight);

	cairo_matrix_t m;
	cairo_get_matrix(cr, &m);
	cairo_matrix_t m2;
	CairoTokenRenderer::fillFromMATRIX(&m2,stageMatrix);
	cairo_set_matrix(cr, &m2);

	cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
	cairo_set_source_rgb(cr, 0, 1, 0);
	cairo_set_line_width(cr, 2);
	cairo_move_to(cr, a.x, a.y);
	cairo_line_to(cr, b.x, b.y);
	cairo_close_path(cr);
	cairo_stroke(cr);


	engineData->exec_glUniform1f(directUniform, 0);
	engineData->exec_glUniform1f(alphaUniform, 1);
	engineData->exec_glUniform4f(colortransMultiplyUniform, 1.0,1.0,1.0,1.0);
	engineData->exec_glUniform4f(colortransAddUniform, 0.0,0.0,0.0,0.0);
	mapCairoTexture(windowWidth, windowHeight);

	cairo_set_matrix(cr, &m);
	cairo_save(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_restore(cr);
#endif
}

void RenderThread::drawDebugRect(float x, float y, float width, float height, const MATRIX &matrix, bool onlyTranslate)
{
#ifdef ENABLE_CAIRO
	lsglLoadIdentity();
	lsglScalef(1.0f,1.0f,1);
	lsglTranslatef(-offsetX,-offsetY,0);
	MATRIX mt = matrix;
	if (onlyTranslate)
	{
		auto tx = mt.x0;
		auto ty = mt.y0;
		mt = MATRIX();
		mt.x0 = tx;
		mt.y0 = ty;
	}
	mt.scale(scaleX, scaleY);
	mt.translate(offsetX,offsetY);

	setMatrixUniform(LSGL_MODELVIEW);

	cairo_t *cr = getCairoContext(windowWidth, windowHeight);

	cairo_matrix_t m;
	cairo_get_matrix(cr, &m);
	cairo_matrix_t m2;
	CairoTokenRenderer::fillFromMATRIX(&m2,mt);
	cairo_set_matrix(cr, &m2);
	cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
	cairo_set_source_rgb(cr, 0.0, 0.5, 1);
	cairo_set_line_width(cr, 1);
	cairo_rectangle(cr, x, y, width, height);
	cairo_stroke(cr);


	engineData->exec_glUniform1f(directUniform, 0);
	engineData->exec_glUniform1f(alphaUniform, 1);
	engineData->exec_glUniform4f(colortransMultiplyUniform, 1.0,1.0,1.0,1.0);
	engineData->exec_glUniform4f(colortransAddUniform, 0.0,0.0,0.0,0.0);
	mapCairoTexture(windowWidth, windowHeight);

	cairo_set_matrix(cr, &m);
	cairo_save(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_restore(cr);
#endif
}

void RenderThread::drawDebugText(const tiny_string& str, const Vector2f& pos)
{
#ifdef ENABLE_CAIRO
	std::list<tiny_string> lines = str.split('\n');
	lsglLoadIdentity();
	lsglScalef(1.0f,1.0f,1);
	lsglTranslatef(-offsetX,-offsetY,0);
	Vector2f realPos = Vector2f(pos.x * scaleX, pos.y * scaleY) + Vector2f(offsetX, offsetY);
	cairo_t *cr = getCairoContext(windowWidth, windowHeight);

	cairo_set_source_rgb(cr, 0.8, 0.8, 0.8);
	for (auto it : lines)
	{
		cairo_move_to(cr, realPos.x, realPos.y);
		cairo_save(cr);
		cairo_show_text(cr, it.raw_buf());
		cairo_restore(cr);
		realPos.y += 20;
	}

	engineData->exec_glUniform1f(directUniform, 0);
	engineData->exec_glUniform1f(alphaUniform, 1);
	engineData->exec_glUniform4f(colortransMultiplyUniform, 1.0,1.0,1.0,1.0);
	engineData->exec_glUniform4f(colortransAddUniform, 0.0,0.0,0.0,0.0);
	mapCairoTexture(windowWidth, windowHeight);
	cairo_restore(cr);
	cairo_save(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_restore(cr);
#endif
}

void RenderThread::addDebugRect(DisplayObject* obj, const MATRIX& matrix, bool scaleDown, const Vector2f& pos, const Vector2f& size, bool onlyTranslate)
{
	MATRIX _matrix = matrix;
	Vector2f _size = size;
	if (obj != nullptr)
	{
		number_t bxmin, bxmax, bymin, bymax;
		obj->getBounds(bxmin, bxmax, bymin, bymax, MATRIX(), false);
		if (_size == Vector2f())
		{
;			float width = bxmin < 0 ? -bxmin+bxmax : bxmax-bxmin;
			float height = bymin < 0 ? -bymin+bymax : bymax-bymin;
			_size = Vector2f(width, height);
		}
		_matrix.translate(bxmin,bymin);
	}
	if (scaleDown)
		_matrix.scale(1/scaleX, 1/scaleY);
	if (_size != Vector2f())
		debugRects.push_back(DebugRect { obj, _matrix, pos, _size, onlyTranslate });
}

void RenderThread::removeDebugRect()
{
	if (!debugRects.empty())
		debugRects.pop_back();
}

void RenderThread::coreRendering()
{
	Locker l(mutexRendering);
	baseFramebuffer=0;
	baseRenderbuffer=0;
	flipvertical=true;
	engineData->exec_glBindFramebuffer_GL_FRAMEBUFFER(0);
	engineData->exec_glFrontFace(false);
	engineData->exec_glDrawBuffer_GL_BACK();
	if (!m_sys->stage->renderStage3D()) // no need to clear the backbuffer when using Stage3D
	{
		//Clear the back buffer
		RGB bg=m_sys->mainClip->getBackground();
		engineData->exec_glClearColor(bg.Red/255.0F,bg.Green/255.0F,bg.Blue/255.0F,1);
		engineData->exec_glClear(CLEARMASK(CLEARMASK::COLOR|CLEARMASK::DEPTH|CLEARMASK::STENCIL));
	}
	engineData->exec_glUseProgram(gpu_program);
	lsglLoadIdentity();
	setMatrixUniform(LSGL_MODELVIEW);
	Vector2f scale = getScale();
	MATRIX initialMatrix;
	initialMatrix.scale(scale.x, scale.y);
	m_sys->stage->render(*this,&initialMatrix);

	for (auto it : debugRects)
		drawDebugRect(it.pos.x, it.pos.y, it.size.x, it.size.y, it.matrix, it.onlyTranslate);
	debugRects.clear();

	if(m_sys->showProfilingData)
		plotProfilingData();

	while (!texturesToDelete.empty())
	{
		uint32_t id = texturesToDelete.front();
		engineData->exec_glDeleteTextures(1,&id);
		texturesToDelete.pop_front();
	}
	handleGLErrors();
	canrender=false;
}

//Renders the error message which caused the VM to stop.
void RenderThread::renderErrorPage(RenderThread *th, bool standalone)
{
	m_sys->getEngineData()->exec_glClearColor(0,0,0,1);
	m_sys->getEngineData()->exec_glClear(CLEARMASK::COLOR);

	NVGcontext* nvgctxt = m_sys->getEngineData()->nvgcontext;
	if (nvgctxt)
	{
		float w = currentframebufferWidth;
		float h = currentframebufferHeight;
		nvgResetTransform(nvgctxt);
		nvgBeginFrame(nvgctxt, w, h, 1.0);
		nvgFontFaceId(nvgctxt,nanoVGdefaultFontID);
		nvgFontSize(nvgctxt,12);
		nvgStrokeWidth(nvgctxt,1);
		nvgFillColor(nvgctxt,nvgRGBAf(0.8, 0.8, 0.8,1.0));
		nvgTextAlign(nvgctxt,NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
		int y = 20;
		nvgTextBox(nvgctxt,10,y,w,"We're sorry, Lightspark encountered a yet unsupported Flash file",nullptr);
		y += 20;
		stringstream errorMsg;
		errorMsg << "SWF file: " << th->m_sys->mainClip->getOrigin().getParsedURL();
		nvgTextBox(nvgctxt,10,y,w,errorMsg.str().c_str(),nullptr);
		y += 20;
		errorMsg.str("");
		errorMsg << "Cause: " << th->m_sys->errorCause;
		tiny_string s = errorMsg.str();
		std::list<tiny_string> msglist = s.split('\n');
		for (auto it = msglist.begin(); it != msglist.end(); it++)
		{
			nvgTextBox(nvgctxt,10,y,w,(*it).raw_buf(),nullptr);
			y += 20;
		}
		if (standalone)
		{
			nvgTextBox(nvgctxt,10,y,w,"Please look at the console output to copy this error",nullptr);
			y += 20;
			nvgTextBox(nvgctxt,10,y,w,"Press 'Ctrl+Q' to exit",nullptr);
		}
		else
		{
			nvgTextBox(nvgctxt,10,y,w,"Press Ctrl+C to copy this error to clipboard",nullptr);
		}
		nvgEndFrame(nvgctxt);

		engineData->exec_glActiveTexture_GL_TEXTURE0(SAMPLEPOSITION::SAMPLEPOS_STANDARD);
		engineData->exec_glBlendFunc(BLEND_ONE,BLEND_ONE_MINUS_SRC_ALPHA);
		engineData->exec_glUseProgram(gpu_program);
	}
	engineData->exec_glEnable_GL_STENCIL_TEST();
	engineData->exec_glStencilMask(0x7f);
	engineData->exec_glStencilFunc(DEPTHSTENCIL_FUNCTION::DEPTHSTENCIL_EQUAL,0x80,0x80);
}

void RenderThread::addUploadJob(ITextureUploadable* u)
{
	mutexUploadJobs.lock();
	if (u->getQueued())
	{
		mutexUploadJobs.unlock();
		return;
	}
	if(m_sys->isShuttingDown() || status!=STARTED)
	{
		u->uploadFence();
		mutexUploadJobs.unlock();
		return;
	}
	u->setQueued();
	uploadJobs.push_back(u);
	uploadNeeded=true;
	mutexUploadJobs.unlock();
	event.signal();
}

ITextureUploadable* RenderThread::getUploadJob()
{
	mutexUploadJobs.lock();
	assert(!uploadJobs.empty());
	ITextureUploadable* ret=uploadJobs.front();
	uploadJobs.pop_front();
	if(uploadJobs.empty())
		uploadNeeded=false;
	mutexUploadJobs.unlock();
	return ret;
}

void RenderThread::draw(bool force)
{
	if(renderNeeded && !force) //A rendering is already queued
		return;
	renderNeeded=true;
	event.signal();
}

void RenderThread::runTick()
{
	tick();
}

void RenderThread::tick()
{
	draw(false);
}

void RenderThread::tickFence()
{
}

void RenderThread::releaseTexture(const TextureChunk& chunk)
{
	uint32_t blocksW=(chunk.width+CHUNKSIZE-1)/CHUNKSIZE;
	uint32_t blocksH=(chunk.height+CHUNKSIZE-1)/CHUNKSIZE;
	uint32_t numberOfBlocks=blocksW*blocksH;
	Locker l(mutexLargeTexture);
	LargeTexture& tex=largeTextures[chunk.texId];
	for(uint32_t i=0;i<numberOfBlocks;i++)
	{
		uint32_t bitOffset=chunk.chunks[i];
		assert(tex.bitmap[bitOffset/8]&(1<<(bitOffset%8)));
		tex.bitmap[bitOffset/8]^=(1<<(bitOffset%8));
	}
}

uint32_t RenderThread::allocateNewGLTexture() const
{
	//Set up the huge texture
	uint32_t tmp;
	engineData->exec_glGenTextures(1,&tmp);
	assert(tmp!=0);
	//If the previous call has not failed these should not fail (in specs, we trust)
	engineData->exec_glBindTexture_GL_TEXTURE_2D(tmp);
	engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MIN_FILTER_GL_LINEAR();
	engineData->exec_glTexParameteri_GL_TEXTURE_2D_GL_TEXTURE_MAG_FILTER_GL_LINEAR();
	//Allocate the texture
	engineData->exec_glTexImage2D_GL_TEXTURE_2D_GL_UNSIGNED_INT_8_8_8_8_HOST(0, largeTextureSize, largeTextureSize, 0, 0);
	if(handleGLErrors())
	{
		LOG(LOG_ERROR,"Can't allocate large texture... Aborting");
		::abort();
	}
	return tmp;
}

RenderThread::LargeTexture& RenderThread::allocateNewTexture(bool direct)
{
	if (!direct)
	{
		//Signal that a new texture is needed
		newTextureNeeded=true;
	}
	//Let's allocate the bitmap for the texture blocks, minumum block size is CHUNKSIZE
	uint32_t bitmapSize=(largeTextureSize/CHUNKSIZE)*(largeTextureSize/CHUNKSIZE)/8;
	uint8_t* bitmap=new uint8_t[bitmapSize];
	memset(bitmap,0,bitmapSize);
	largeTextures.emplace_back(bitmap);
	if (direct)
		handleNewTexture();
	return largeTextures.back();
}

bool RenderThread::allocateChunkOnTextureCompact(LargeTexture& tex, TextureChunk& ret, uint32_t blocksW, uint32_t blocksH)
{
	//Find a contiguos set of blocks
	uint32_t start;
	uint32_t blockPerSide=largeTextureSize/CHUNKSIZE;
	uint32_t bitmapSize=blockPerSide*blockPerSide;
	for(start=0;start<bitmapSize;start++)
	{
		bool badRect=false;
		//TODO: correct rect lookup
		for(uint32_t i=0;i<blocksH;i++)
		{
			for(uint32_t j=0;j<blocksW;j++)
			{
				uint32_t bitOffset=start+i*blockPerSide+j;
				if(bitOffset>=bitmapSize)
				{
					badRect=true;
					break;
				}
				if(tex.bitmap[bitOffset/8]&(1<<(bitOffset%8)))
				{
					badRect=true;
					break;
				}
			}
			if(badRect)
				break;
		}
		if(!badRect)
			break;
	}
	if(start==bitmapSize)
		return false;
	//Now set all those blocks are used
	for(uint32_t i=0;i<blocksH;i++)
	{
		for(uint32_t j=0;j<blocksW;j++)
		{
			uint32_t bitOffset=start+i*blockPerSide+j;
			tex.bitmap[bitOffset/8]|=1<<(bitOffset%8);
			ret.chunks[i*blocksW+j]=bitOffset;
		}
	}
	return true;
}

bool RenderThread::allocateChunkOnTextureSparse(LargeTexture& tex, TextureChunk& ret, uint32_t blocksW, uint32_t blocksH)
{
	//Allocate a sparse set of texture chunks
	uint32_t found=0;
	uint32_t blockPerSide=largeTextureSize/CHUNKSIZE;
	uint32_t bitmapSize=blockPerSide*blockPerSide;
	//TODO: use the already allocated array
	uint32_t* tmp=new uint32_t[blocksW*blocksH];
	for(uint32_t i=0;i<bitmapSize;i++)
	{
		if((tex.bitmap[i/8]&(1<<(i%8)))==0)
		{
			tex.bitmap[i/8]|=1<<(i%8);
			tmp[found]=i;
			found++;
			if(found==(blocksW*blocksH))
				break;
		}
	}
	if(found<blocksW*blocksH)
	{
		//This is considered the unfrequent case
		for(uint32_t i=0;i<found;i++)
		{
			uint32_t bitOffset=tmp[i];
			assert(tex.bitmap[bitOffset/8]&(1<<(bitOffset%8)));
			tex.bitmap[bitOffset/8]^=(1<<(bitOffset%8));
		}
		delete[] tmp;
		return false;
	}
	else
	{
		delete[] ret.chunks;
		ret.chunks=tmp;
		return true;
	}
}

TextureChunk RenderThread::allocateTexture(uint32_t w, uint32_t h, bool compact, bool direct)
{
	assert(w && h);
	Locker l(mutexLargeTexture);
	//Find the number of blocks needed for the given w and h
	TextureChunk ret(w, h);
	uint32_t blocksW=(ret.width+CHUNKSIZE_REAL-1)/CHUNKSIZE_REAL;
	uint32_t blocksH=(ret.height+CHUNKSIZE_REAL-1)/CHUNKSIZE_REAL;
	//Try to find a good place in the available textures
	uint32_t index=0;
	for(index=0;index<largeTextures.size();index++)
	{
		if(compact)
		{
			if(allocateChunkOnTextureCompact(largeTextures[index], ret, blocksW, blocksH))
			{
				ret.texId=index;
				return ret;
			}
		}
		else
		{
			if(allocateChunkOnTextureSparse(largeTextures[index], ret, blocksW, blocksH))
			{
				ret.texId=index;
				return ret;
			}
		}
	}
	//No place found, allocate a new one and try on that
	LargeTexture& tex=allocateNewTexture(direct);
	bool done;
	if(compact)
		done=allocateChunkOnTextureCompact(tex, ret, blocksW, blocksH);
	else
		done=allocateChunkOnTextureSparse(tex, ret, blocksW, blocksH);
	if(!done)
	{
		//We were not able to allocate the whole surface on a single page
		LOG(LOG_NOT_IMPLEMENTED,"Support multi page surface allocation:"<<w<<"x"<<h);
		ret.makeEmpty();
	}
	else
		ret.texId=index;
	return ret;
}

void RenderThread::loadChunkBGRA(const TextureChunk& chunk, uint32_t w, uint32_t h, uint8_t* data)
{
	//Fast bailout if the TextureChunk is not valid
	if(chunk.chunks==nullptr || data == nullptr)
		return;
	engineData->exec_glActiveTexture_GL_TEXTURE0(SAMPLEPOSITION::SAMPLEPOS_STANDARD);
	engineData->exec_glBindTexture_GL_TEXTURE_2D(largeTextures[chunk.texId].id);
	//TODO: Detect continuos
	//The size is ok if doesn't grow over the allocated size
	//this allows some alignment freedom
	const uint32_t numberOfChunks=chunk.getNumberOfChunks();
	const uint32_t blocksPerSide=largeTextureSize/CHUNKSIZE;
	const uint32_t blocksW=((w+CHUNKSIZE_REAL-1)/CHUNKSIZE_REAL);
	uint8_t data_clamp[4*CHUNKSIZE*CHUNKSIZE];
	for(uint32_t i=0;i<numberOfChunks;i++)
	{
		uint32_t curX=(i%blocksW)*CHUNKSIZE_REAL;
		uint32_t curY=(i/blocksW)*CHUNKSIZE_REAL;
		if (curX > w || curY > h)
			break;
		uint32_t sizeX=min(int(w-curX),CHUNKSIZE_REAL)+2;
		uint32_t sizeY=min(int(h-curY),CHUNKSIZE_REAL)+2;
		const uint32_t blockX=((chunk.chunks[i]%blocksPerSide)*CHUNKSIZE);
		const uint32_t blockY=((chunk.chunks[i]/blocksPerSide)*CHUNKSIZE);

		// copy chunk data
		for(uint32_t j=1;j<sizeY-1;j++) {
			memcpy(data_clamp+4*j*sizeX+4, data+4*w*((j-1)+curY)+4*curX, (sizeX-2)*4);
		}
		for (uint32_t j = 0; j < sizeY; j++)
		{
			// clamp left border to edge
			data_clamp[j*sizeX*4  ] = data_clamp[j*sizeX*4+4  ];
			data_clamp[j*sizeX*4+1] = data_clamp[j*sizeX*4+4+1];
			data_clamp[j*sizeX*4+2] = data_clamp[j*sizeX*4+4+2];
			data_clamp[j*sizeX*4+3] = data_clamp[j*sizeX*4+4+3];

			// clamp right border to edge
			data_clamp[j*sizeX*4 + (sizeX-1)*4  ] = data_clamp[j*sizeX*4 + (sizeX-2)*4  ];
			data_clamp[j*sizeX*4 + (sizeX-1)*4+1] = data_clamp[j*sizeX*4 + (sizeX-2)*4+1];
			data_clamp[j*sizeX*4 + (sizeX-1)*4+2] = data_clamp[j*sizeX*4 + (sizeX-2)*4+2];
			data_clamp[j*sizeX*4 + (sizeX-1)*4+3] = data_clamp[j*sizeX*4 + (sizeX-2)*4+3];
		}
		// clamp top border to edge
		memcpy(data_clamp, data_clamp+4*sizeX, sizeX*4);
		// clamp bottom border to edge
		memcpy(data_clamp+(sizeY-1)*sizeX*4, data_clamp+(sizeY-2)*sizeX*4, sizeX*4);
		engineData->exec_glTexSubImage2D_GL_TEXTURE_2D(0, blockX, blockY, sizeX, sizeY, data_clamp);
	}
}

void RenderThread::addRenderCallBitmap(BitmapContainer* bm, Bitmap* tempBitmap)
{
	Locker l(bm->getRenderData()->mutexRenderCallBitmaps);
	if(m_sys->isShuttingDown() || !EngineData::enablerendering)
	{
		tempBitmap->decRef();
		return;
	}
	bm->getRenderData()->rendercallBitmaps.push_back(tempBitmap);
}
void RenderThread::renderBitmap(BitmapContainer* bm, Bitmap* tempBitmap, bool wait)
{
	if(m_sys->isShuttingDown() || !EngineData::enablerendering)
	{
		if (tempBitmap)
			tempBitmap->decRef();
		return;
	}
	if (!ACQUIRE_READ(bm->getRenderData()->hasRenderCalls) || bm->isEmpty() || bm->getWidth()==0 || bm->getHeight()==0)
	{
		mutexRenderToBitmapContainer.unlock();
		return;
	}
	if (tempBitmap)
	{
		Locker l(bm->getRenderData()->mutexRenderCallBitmaps);
		bm->getRenderData()->rendercallBitmaps.push_back(tempBitmap);
	}
	bm->getRenderData()->needswait=wait;
	bm->incRef();
	mutexRenderToBitmapContainer.lock();
	if (bitmapContainerToRenderTo.empty())
		bitmapContainerToRenderTo.push(std::queue<_NR<BitmapContainer>>());
	bitmapContainerToRenderTo.back().push(_MR(bm));
	RELEASE_WRITE(renderToBitmapContainerNeeded,true);
	if (wait)
	{
		RELEASE_WRITE(renderToBitmapContainerWait,true);
		event.signal();
		mutexRenderToBitmapContainer.unlock();
		bm->renderevent.wait(); // wait until render thread has completed rendering to BitmapContainer
		RELEASE_WRITE(renderToBitmapContainerWait,false);
		bm->setNeedsClear(false);
	}
	else
	{
		bitmapContainerToRenderTo.push(std::queue<_NR<BitmapContainer>>());
		mutexRenderToBitmapContainer.unlock();
	}
}

