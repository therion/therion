/**
* @file lxGLC.cxx
* Loch GL canvas implementation.
*/

/* Copyright (C) 2004 Stacho Mudrak
* 
* $Date: $
* $RCSfile: $
* $Revision: $
*/

#include <math.h>
#include <stdlib.h>
#include <wx/dcclient.h>
#include <wx/stattext.h>
#include <stdio.h>
#include <vtkVersionMacros.h>
#include <vtkCellArray.h>
#include <vtkPointData.h>
#include <vtkDataArray.h>
#include <math.h>

#ifdef _MSC_VER
#include <Windows.h>
#endif

#ifdef LXMACOSX
#include <OpenGL/gl.h>
#include <OpenGL/glu.h>
#else
#ifdef LXLINUX
#define GL_GLEXT_PROTOTYPES
#endif
#include <GL/gl.h>
#include <GL/glu.h>
#ifdef LXLINUX
#include <GL/glx.h>
#include <GL/glxext.h>
#endif
#endif

#include "lxGLC.h"
#include "lxGUI.h"
#include "lxData.h"
#include "lxSetup.h"
#include "lxSView.h"
#include "lxPres.h"
#include "lxFNT6x13_bdf.h"
#include "lxFNT10x20_bdf.h"
#include "lxFNTFreeSans_ttf.h"
#include "lxRender.h"
#ifdef LOCH_VTK_BRIDGE
#include "lxVTKBridge.h"
#endif

#include <TR/tr.h>

#include <fmt/format.h>

#include <numbers>
#include <chrono>
#include <cstdlib>
#include <cstring>

namespace {

using BaselineClock = std::chrono::steady_clock;

bool baselineProfileEnabled()
{
  static const bool enabled = [] {
    const char * value = std::getenv("LOCH_BASELINE_PROFILE");
    return value != nullptr && value[0] == '1' && value[1] == '\0';
  }();
  return enabled;
}

bool baselineFpsEnabled()
{
  static const bool enabled = [] {
    const char * value = std::getenv("LOCH_BASELINE_FPS");
    return value != nullptr && value[0] == '1' && value[1] == '\0';
  }();
  return enabled;
}

double baselineMilliseconds(BaselineClock::time_point start)
{
  return std::chrono::duration<double, std::milli>(BaselineClock::now() - start).count();
}

} // namespace

#define LXTRCBORDER (this->m_renderData->m_scaleMode == LXRENDER_FIT_SCREEN ? 0 : 16)

BEGIN_EVENT_TABLE(lxGLCanvas, wxGLCanvas)
EVT_LEFT_DCLICK(lxGLCanvas::OnMouseDouble)
EVT_RIGHT_DCLICK(lxGLCanvas::OnMouseDouble)
EVT_LEFT_DOWN(lxGLCanvas::OnMouseDown)
EVT_LEFT_UP(lxGLCanvas::OnMouseUp)
EVT_MIDDLE_DOWN(lxGLCanvas::OnMouseDown)
EVT_MIDDLE_UP(lxGLCanvas::OnMouseUp)
EVT_RIGHT_DOWN(lxGLCanvas::OnMouseDown)
EVT_RIGHT_UP(lxGLCanvas::OnMouseUp)
EVT_MOTION(lxGLCanvas::OnMouseMove)
EVT_MOUSEWHEEL(lxGLCanvas::OnMouseWheel)
EVT_SIZE(lxGLCanvas::OnSize)
EVT_PAINT(lxGLCanvas::OnPaint)
EVT_ERASE_BACKGROUND(lxGLCanvas::OnEraseBackground)
EVT_ENTER_WINDOW(lxGLCanvas::OnEnterWindow )
EVT_CHAR(lxGLCanvas::OnKeyPress)
EVT_IDLE(lxGLCanvas::OnIdle)
EVT_MOUSE_CAPTURE_LOST(lxGLCanvas::OnMouseCaptureLost)
END_EVENT_TABLE()


// static const GLubyte srf16tex[48] = {
//   0, 0, 0, 255, 255, 255, 255, 255, 255, 0, 0, 0, 
//     255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 
//     255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 
//     0, 0, 0, 255, 255, 255, 255, 255, 255, 0, 0, 0
// };

int wx_gl_window_attribs[] = {
	WX_GL_RGBA,
	WX_GL_DOUBLEBUFFER,
	WX_GL_DEPTH_SIZE, 24,
	0 };

#if defined(LOCH_VTK_BRIDGE) && !defined(LXLINUX)
namespace {
const wxGLContextAttrs* vtkContextAttributes()
{
  static wxGLContextAttrs attrs;
  static const bool ready = [] {
    attrs.CoreProfile().OGLVersion(3, 2).EndList();
    return true;
  }();
  (void)ready;
  return &attrs;
}
}
#endif


lxGLCanvas::lxGLCanvas(struct lxSetup * stp, struct lxData * dat, 
                       wxWindow *parent, wxWindowID id,
                       const wxPoint& pos, const wxSize& size, long style, const wxString& name)
                       : wxGLCanvas(parent, id, wx_gl_window_attribs, pos, size, style, name),
#ifdef LOCH_VTK_BRIDGE
#ifdef LXLINUX
                         // wxGTK/GLX on Xwayland can reject versioned context
                         // creation with BadValue. Validate the actual context
                         // version before handing it to VTK instead.
                         ctx(this)
#else
                         ctx(this, nullptr, vtkContextAttributes())
#endif
#else
                         ctx(this)
#endif
{
  this->frame = NULL;
  this->data = dat;
  this->setup = stp;
  this->ww = 100;
  this->wh = 100;
  this->mx = 0;
  this->my = 0;

  this->m_sList = 0;
  this->m_sFixList = 0;
  this->m_sEntList = 0;
  this->m_sStList = 0;
  this->m_oList = 0;
  this->m_oFixList = 0;
  this->m_oEntList = 0;
  this->m_oStList = 0;

  this->m_lic = 0;

  this->m_sInit = true;
  this->m_sInitReset = true;
  this->m_isO = false;

  this->m_renderData = NULL;

  // fonts initialization
  FT_Library library = OGLFT::Library::instance();
  FT_New_Memory_Face(library, lxFNT10x20_bdf, lxFNT10x20_bdf_size, 0, &this->m_ftFace1);
  FT_New_Memory_Face(library, lxFNT6x13_bdf, lxFNT6x13_bdf_size, 0, &this->m_ftFace2);
  FT_New_Memory_Face(library, lxFNTFreeSans_ttf, lxFNTFreeSans_ttf_size, 0, &this->m_ftFace3);

  this->m_fntTitleS = new OGLFT::Monochrome(this->m_ftFace1);
  this->m_fntNumericS = new OGLFT::Monochrome(this->m_ftFace2);

  this->m_fntTitleO = new OGLFT::Filled(this->m_ftFace3);
  this->m_fntNumericO = new OGLFT::Filled(this->m_ftFace3);

  this->m_TRC = NULL;

  this->m_sMoveLock = LXGLCML_NONE;

  this->m_sCameraAutoRotate = false;
  this->m_sCameraLockRotation = false;
  this->m_sCameraWalkMode = false;
  this->m_sCameraAutoRotateAngle = 1.0;

  this->m_maxTSizeO = 0;
  this->m_maxTSizeS = 0;

  this->m_initTextures = true;

  this->m_baselineTimer.SetOwner(this);
  this->Bind(wxEVT_TIMER, &lxGLCanvas::OnBaselineTimer, this, this->m_baselineTimer.GetId());

#ifdef LOCH_VTK_BRIDGE
  this->m_vtkBridge = std::make_unique<lxVTKBridge>(*this, this->ctx, *this->setup, *this->data);
#endif

}


bool lxGLCanvas::IsRenderingOff()
{
  return (m_isO && (this->m_renderData->m_scaleMode != LXRENDER_FIT_SCREEN));
}



lxGLCanvas::~lxGLCanvas()
{
  this->m_baselineTimer.Stop();
#ifdef LOCH_VTK_BRIDGE
  this->m_vtkBridge.reset();
#endif
  this->TRCDestroy();
  delete this->m_fntTitleS;
  delete this->m_fntNumericS;
  delete this->m_fntTitleO;
  delete this->m_fntNumericO;
  FT_Done_Face(this->m_ftFace1);
  FT_Done_Face(this->m_ftFace2);
  FT_Done_Face(this->m_ftFace3);
}


void lxGLCanvas::OnEnterWindow( wxMouseEvent& WXUNUSED(event) )
{
  //this->SetFocus();
}


void lxGLCanvas::RenderScreen()
{

  glViewport(0, 0, (GLint) this->ww, (GLint) this->wh);
  if (this->m_sInit) this->InitializeS();
  const auto sceneStart = BaselineClock::now();
  if (this->setup->cam_anaglyph) {

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0.0, 0.0, 0.0, 1.0);
    glClear(GL_COLOR_BUFFER_BIT);

    this->setup->cam_anaglyph_left = false;
    this->SetCamera();
    this->SetColorMask();
    glCallList(this->m_sList);  

    this->setup->cam_anaglyph_left = true;
    this->SetCamera();
    this->SetColorMask();
    glCallList(this->m_sList);  

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

  } else {

    this->SetCamera();
    glCallList(this->m_sList);

  }
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

  const double sceneMs = baselineMilliseconds(sceneStart);
  const auto stationsStart = BaselineClock::now();
  this->RenderOffList();
  const double stationsMs = baselineMilliseconds(stationsStart);

  const auto indicatorsStart = BaselineClock::now();
  if (this->setup->m_vis_indicators)
    this->RenderInds();

  if (baselineProfileEnabled())
    fprintf(stderr, "LOCH_BASELINE screen %ld %ld scene_submit_ms=%.3f stations_ms=%.3f indicators_ms=%.3f\n",
            this->ww, this->wh, sceneMs, stationsMs, baselineMilliseconds(indicatorsStart));

}

void lxGLCanvas::OnMouseCaptureLost(wxMouseCaptureLostEvent& WXUNUSED(event)) {}




void lxGLCanvas::OnPaint( wxPaintEvent& WXUNUSED(event))
{

  wxPaintDC dc(this);

#ifdef LOCH_VTK_BRIDGE
  if (!this->ctx.SetCurrent(*this))
    return;
  if (!this->m_vtkContextChecked) {
    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major = 0, minor = 0;
    this->m_vtkContextSuitable = version != nullptr &&
      std::sscanf(version, "%d.%d", &major, &minor) == 2 &&
      (major > 3 || (major == 3 && minor >= 2));
    const char* vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    fprintf(stderr, "LOCH_VTK OpenGL vendor=%s renderer=%s version=%s suitable=%d\n",
            vendor != nullptr ? vendor : "unknown",
            renderer != nullptr ? renderer : "unknown",
            version != nullptr ? version : "unknown", this->m_vtkContextSuitable ? 1 : 0);
    this->m_vtkContextChecked = true;
  }
  if (!this->m_vtkContextSuitable)
    return;
  if (this->m_vtkBridge && this->frame)
    this->m_vtkBridge->SetUnits(this->frame->m_iniUnits);
  if (!this->m_isO && this->m_vtkBridge &&
      this->m_vtkBridge->Render(int(this->ww), int(this->wh), this->m_sCameraWalkMode))
    this->SwapBuffers();
  return;
#endif

  if (!this->m_isO) {
    this->ctx.SetCurrent(*this);
    if (baselineProfileEnabled()) {
      static bool reported = false;
      if (!reported) {
        auto glString = [](GLenum name) {
          const GLubyte * value = glGetString(name);
          return value != nullptr ? reinterpret_cast<const char *>(value) : "unknown";
        };
        fprintf(stderr, "LOCH_BASELINE gl vendor=%s renderer=%s version=%s viewport=%ldx%ld scale=%.3f\n",
                glString(GL_VENDOR), glString(GL_RENDERER), glString(GL_VERSION),
                this->ww, this->wh, this->GetContentScaleFactor());
#ifdef LXLINUX
        Display * display = glXGetCurrentDisplay();
        const GLXDrawable drawable = glXGetCurrentDrawable();
        const char * extensions = display != nullptr ?
          glXQueryExtensionsString(display, DefaultScreen(display)) : nullptr;
        if (display != nullptr && drawable != 0 && extensions != nullptr &&
            std::strstr(extensions, "GLX_EXT_swap_control") != nullptr) {
          unsigned int interval = 0;
          glXQueryDrawable(display, drawable, GLX_SWAP_INTERVAL_EXT, &interval);
          fprintf(stderr, "LOCH_BASELINE swap_interval=%u api=GLX_EXT_swap_control\n", interval);
        } else {
          fprintf(stderr, "LOCH_BASELINE swap_interval=unknown\n");
        }
#endif
        reported = true;
      }
    }
    const auto frameStart = BaselineClock::now();
#ifdef LXLINUX
    GLuint gpuQuery = 0;
    if (const char * gpu = std::getenv("LOCH_BASELINE_GPU");
        gpu != nullptr && std::strcmp(gpu, "1") == 0) {
      int major = 0, minor = 0;
      const char * version = reinterpret_cast<const char *>(glGetString(GL_VERSION));
      if (version != nullptr && sscanf(version, "%d.%d", &major, &minor) == 2 &&
          (major > 3 || (major == 3 && minor >= 3))) {
        glGenQueries(1, &gpuQuery);
        if (gpuQuery != 0) glBeginQuery(GL_TIME_ELAPSED, gpuQuery);
      }
    }
#endif
    this->RenderScreen();
#ifdef LXLINUX
    if (gpuQuery != 0) {
      glEndQuery(GL_TIME_ELAPSED);
      GLuint64 nanoseconds = 0;
      glGetQueryObjectui64v(gpuQuery, GL_QUERY_RESULT, &nanoseconds);
      fprintf(stderr, "LOCH_BASELINE gpu_render_ms=%.3f\n", double(nanoseconds) / 1000000.0);
      glDeleteQueries(1, &gpuQuery);
    }
#endif
    const double renderMs = baselineMilliseconds(frameStart);
    const auto swapStart = BaselineClock::now();
    SwapBuffers();
    if (baselineProfileEnabled())
      fprintf(stderr, "LOCH_BASELINE paint render_submit_ms=%.3f swap_ms=%.3f total_ms=%.3f\n",
              renderMs, baselineMilliseconds(swapStart), baselineMilliseconds(frameStart));
    if (baselineFpsEnabled() && this->m_baselineTimer.IsRunning()) {
      static BaselineClock::time_point intervalStart = BaselineClock::now();
      static long frameCount = 0;
      frameCount++;
      const double seconds = std::chrono::duration<double>(BaselineClock::now() - intervalStart).count();
      if (seconds >= 5.0) {
        fprintf(stderr, "LOCH_BASELINE fps=%.3f frames=%ld seconds=%.3f\n",
                double(frameCount) / seconds, frameCount, seconds);
        frameCount = 0;
        intervalStart = BaselineClock::now();
      }
    }
  }

}


void lxGLCanvas::ForceRefresh(bool updateTB)
{
  this->Refresh(false);
  if (updateTB)
    this->frame->SetupUpdate();
}



void lxGLCanvas::OnSize(wxSizeEvent& event)
{
  // set GL viewport (not called by wxGLCanvas::OnSize on all platforms...)
  int w, h;
  this->GetClientSize(&w, &h);
  if (h > 0)
    this->setup->cam_width = double((GLfloat) w / (GLfloat) h);
  w = int(this->GetContentScaleFactor() * w);
  h = int(this->GetContentScaleFactor() * h);
  this->ww = w;
  this->wh = h;
#ifdef LOCH_VTK_BRIDGE
  if (w > 0 && h > 0)
    this->Refresh(false);
#endif
#ifdef __WXMSW__
  this->ForceRefresh();
#endif

  // this is also necessary to update the context on some platforms
  event.Skip();
}


void lxGLCanvas::OnEraseBackground(wxEraseEvent& WXUNUSED(event))
{
  // Do nothing, to avoid flashing.
}


void lxGLCanvas::InitializeS()
{
  wxSizeEvent tmpe;
  OnSize(tmpe);
  this->OpenGLInit();
  //this->SetFontColors();
  this->UpdateRenderContents();
  this->UpdateRenderList();
  if (this->m_sInitReset) {
    this->setup->ResetCamera();
    this->m_sInitReset = false;    
  }
  this->m_sInit = false;    
}



void lxGLCanvas::UpdateRenderList()
{
#ifdef LOCH_VTK_BRIDGE
  if (this->m_vtkBridge) {
    if (this->frame)
      this->m_vtkBridge->SetUnits(this->frame->m_iniUnits);
    this->m_vtkBridge->UpdateScene(this->shift);
  }
  return;
#endif
  const auto start = BaselineClock::now();
  this->ctx.SetCurrent(*this);
  if (this->m_sList == 0) 
    this->m_sList = glGenLists(1);
  glNewList(this->m_sList, GL_COMPILE);
  this->RenderAll();
  glEndList();
  if (baselineProfileEnabled())
    fprintf(stderr, "LOCH_BASELINE compile_list_ms=%.3f\n", baselineMilliseconds(start));
}



void lxGLCanvas::UpdateRenderContents()
{
  const auto start = BaselineClock::now();
  this->setup->UpdateData();
#ifdef LOCH_VTK_BRIDGE
  this->shift = (this->setup->data_limits.max + this->setup->data_limits.min) / 2.0;
  return; // No fixed-function texture upload in the VTK context.
#endif
  const double updateDataMs = baselineMilliseconds(start);
  if (!this->data->m_textureSurface.image.data.empty()) {
    GLint newTSizeO, newTSizeS;
    newTSizeO = this->m_maxTSizeO;
    newTSizeS = this->m_maxTSizeS;
    if (this->m_isO) {
      glGetIntegerv(GL_MAX_TEXTURE_SIZE, &newTSizeO);
      if (newTSizeO > 4096) newTSizeO = 4096;
      //printf("MaxTSizeO: %d\n", newTSizeO);
      if (newTSizeS == 0) {
        newTSizeS = newTSizeO;
      }
    } else {
      glGetIntegerv(GL_MAX_TEXTURE_SIZE, &newTSizeS);
      if (newTSizeS > 4096) newTSizeS = 4096;
      //printf("MaxTSizeS: %d\n", newTSizeS);
      if (newTSizeO == 0) {
        newTSizeO = newTSizeS;
      }
    }  
    if ((this->data->m_textureSurface.texS == NULL) || (this->m_maxTSizeO != newTSizeO) || (this->m_maxTSizeS != newTSizeS)) {
      this->m_maxTSizeS = newTSizeS;
      this->m_maxTSizeO = newTSizeO;
      this->ctx.SetCurrent(*this);
      this->data->m_textureSurface.CreateTexImages(this->m_maxTSizeS, this->m_maxTSizeO);
    }
    if (this->m_initTextures) {
      glGenTextures(1, & this->m_idTexSurface);
      glGenTextures(1, & this->m_idTexStation);
	  this->m_initTextures = false;
    }
    glBindTexture(GL_TEXTURE_2D, this->m_idTexSurface);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (this->m_isO) {
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 
        this->data->m_textureSurface.texSizeO, this->data->m_textureSurface.texSizeO, 0, GL_RGB, GL_UNSIGNED_BYTE, 
        (this->setup->cam_anaglyph && this->setup->cam_anaglyph_bw) ? this->data->m_textureSurface.texObw : this->data->m_textureSurface.texO);
    } else {
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 
        this->data->m_textureSurface.texSizeS, this->data->m_textureSurface.texSizeS, 0, GL_RGB, GL_UNSIGNED_BYTE,
        (this->setup->cam_anaglyph && this->setup->cam_anaglyph_bw) ? this->data->m_textureSurface.texSbw : this->data->m_textureSurface.texS);
    }
  }
  this->shift = 
    (this->setup->data_limits.max + this->setup->data_limits.min) / 2.0;  
  if (baselineProfileEnabled())
    fprintf(stderr, "LOCH_BASELINE update_data_ms=%.3f contents_total_ms=%.3f\n",
            updateDataMs, baselineMilliseconds(start));
}



void lxGLCanvas::UpdateContents()
{
  this->UpdateRenderContents();
  this->UpdateRenderList();
  this->ForceRefresh();
}



void lxGLCanvas::OnMouseUp(wxMouseEvent& event)
{
  switch (this->m_sMoveLock) {
    case LXGLCML_ZOOM:
    case LXGLCML_ROTATE:
    case LXGLCML_ZOOM2ROTATE:
      if (event.LeftUp())
        this->m_sMoveLock = LXGLCML_NONE;
      break;
    case LXGLCML_PANX:
    case LXGLCML_PANY:
    case LXGLCML_PANX2Y:
      if ((this->mx == event.GetX()) && (this->my == event.GetY())) {
        this->PopupMenu(this->frame->m_toolMenu);
      }
      if (event.RightUp() || (event.LeftUp() && this->m_sMoveSingle))
        this->m_sMoveLock = LXGLCML_NONE;
      break;
    case LXGLCML_TILT:
      if (event.MiddleUp() || (event.LeftUp() && this->m_sMoveSingle))
        this->m_sMoveLock = LXGLCML_NONE;
      break;
    case LXGLCML_WALK:
      if (event.MiddleUp())
        this->m_sMoveLock = LXGLCML_NONE;
      break;
    case LXGLCML_LOOK:
      if (event.LeftUp())
        this->m_sMoveLock = LXGLCML_NONE;
      break;
  }
  if ((this->m_sMoveLock == LXGLCML_NONE) && (this->HasCapture())) {
    this->ReleaseMouse();
  }

}

void lxGLCanvas::SetColorMask()
{
  switch (this->setup->cam_anaglyph_glasses) {
    // red & cyan
    case 0:
      if (this->setup->cam_anaglyph_left)
        glColorMask(GL_TRUE, GL_FALSE, GL_FALSE, GL_TRUE);
      else
        glColorMask(GL_FALSE, GL_TRUE, GL_TRUE, GL_TRUE);
      break;
      // red & green
    case 1:
      if (this->setup->cam_anaglyph_left)
        glColorMask(GL_TRUE, GL_FALSE, GL_FALSE, GL_TRUE);
      else
        glColorMask(GL_FALSE, GL_TRUE, GL_FALSE, GL_TRUE);
      break;
      // red & blue
    case 2:
      if (this->setup->cam_anaglyph_left)
        glColorMask(GL_TRUE, GL_FALSE, GL_FALSE, GL_TRUE);
      else
        glColorMask(GL_FALSE, GL_FALSE, GL_TRUE, GL_TRUE);
      break;
      // yellow & blue
    case 3:
      if (this->setup->cam_anaglyph_left)
        glColorMask(GL_TRUE, GL_TRUE, GL_FALSE, GL_TRUE);
      else
        glColorMask(GL_FALSE, GL_FALSE, GL_TRUE, GL_TRUE);
      break;
      // cyan & red
    case 4:
      if (this->setup->cam_anaglyph_left)
        glColorMask(GL_FALSE, GL_TRUE, GL_TRUE, GL_TRUE);
      else
        glColorMask(GL_TRUE, GL_FALSE, GL_FALSE, GL_TRUE);
      break;
      // green & red
    case 5:
      if (this->setup->cam_anaglyph_left)
        glColorMask(GL_FALSE, GL_TRUE, GL_FALSE, GL_TRUE);
      else
        glColorMask(GL_TRUE, GL_FALSE, GL_FALSE, GL_TRUE);
      break;
      // blue & red
    case 6:
      if (this->setup->cam_anaglyph_left)
        glColorMask(GL_FALSE, GL_FALSE, GL_TRUE, GL_TRUE);
      else
        glColorMask(GL_TRUE, GL_FALSE, GL_FALSE, GL_TRUE);
      break;
      // yellow & blue
    default:
      if (this->setup->cam_anaglyph_left)
        glColorMask(GL_FALSE, GL_FALSE, GL_TRUE, GL_TRUE);
      else
        glColorMask(GL_TRUE, GL_TRUE, GL_FALSE, GL_TRUE);
      break;
  }
}


bool lxGLCanvas::CameraAutoRotate() {
  if (this->m_sCameraAutoRotate)	{
    this->setup->RotateCameraF(this->m_sCameraAutoRotateAngle);
    auto start = this->m_sCameraAutoRotateSWatch.Time();
    this->ForceRefresh();
    auto elapsed = this->m_sCameraAutoRotateSWatch.Time() - start;
    if (elapsed < 10) wxMilliSleep(10 - elapsed);
    this->m_sCameraAutoRotateCounter++;
    if (this->m_sCameraAutoRotateSWatch.Time() > 1000) {  
      dynamic_cast<wxStaticText*>(this->frame->m_viewpointSetupDlg->FindWindow(LXVSTP_RENSPEED))->SetLabel(
        wxString::Format(_("Rendering at %.1f fps."), 1000.0 * double(this->m_sCameraAutoRotateCounter) / double(this->m_sCameraAutoRotateSWatch.Time())));
      this->m_sCameraAutoRotateCounter = 0;
      this->m_sCameraAutoRotateSWatch.Start();
    }
    return true;
  } else
    return false;
}

long lxGLCanvas::GetPresentationSceneCount() {
  wxXmlNode * r = this->frame->m_pres->GetRoot();
  wxXmlNode * n;
  long count = 0;

  if (r == NULL)
    return 0;

  n = r->GetChildren();
  while (n != NULL) {
    if (n->GetName() == _T("Scene"))
      count++;
    n = n->GetNext();
  }

  return count;
}

wxXmlNode * lxGLCanvas::GetPresentationScene(long index) {
  wxXmlNode * r = this->frame->m_pres->GetRoot();
  wxXmlNode * n;
  long c = 0;

  if (r == NULL)
    return NULL;

  n = r->GetChildren();
  while (n != NULL) {
    if (n->GetName() == _T("Scene")) {
      if (index == c)
        return n;
      c++;
    }
    n = n->GetNext();
  }

  return NULL;
}

bool lxGLCanvas::GetPresentationLoopAnimation() {
  wxXmlNode * r = this->frame->m_pres->GetRoot();
  wxString value;

  if (r == NULL)
    return true;

  value = r->GetAttribute(_T("loop-animation"), _T("true"));
  return (value != _T("false")) && (value != _T("0"));
}

bool lxGLCanvas::GetPresentationSceneChanges() {
  wxXmlNode * r = this->frame->m_pres->GetRoot();
  wxString value;

  if (r == NULL)
    return false;

  value = r->GetAttribute(_T("scene-changes"), _T("false"));
  return (value == _T("true")) || (value == _T("1"));
}

void lxGLCanvas::ApplyPresentationScene(long index) {
  if (!this->GetPresentationSceneChanges() || (index == this->m_sCameraPresentationAppliedScene))
    return;

  wxXmlNode * scene = this->GetPresentationScene(index);
  if (scene == NULL)
    return;

  this->setup->LoadSceneFromXMLNode(scene);
  this->m_sCameraPresentationAppliedScene = index;
  this->UpdateRenderContents();
  this->UpdateRenderList();
}

void lxGLCanvas::SelectPresentationScene(long index) {
  if ((this->frame == NULL) || (this->frame->m_presentationDlg == NULL))
    return;

  this->frame->m_presentationDlg->SelectScene(index);
}

double lxGLCanvas::GetPresentationSceneDuration(wxXmlNode * n) {
  wxString duration;
  double seconds;

  if (n != NULL)
    duration = n->GetAttribute(_T("duration"), wxEmptyString);

  if (duration.empty() || !duration.ToDouble(&seconds) || (seconds <= 0.0))
    seconds = 3.0;

  return seconds;
}

long lxGLCanvas::GetPresentationSceneRotations(wxXmlNode * n) {
  wxString rotations;
  long value;

  if (n != NULL)
    rotations = n->GetAttribute(_T("rotations"), wxEmptyString);

  if (rotations.empty() || !rotations.ToLong(&value))
    value = 0;

  return value;
}

double lxGLCanvas::GetPresentationSceneRotationDuration(wxXmlNode * n) {
  wxString duration;
  double seconds;

  if (n != NULL)
    duration = n->GetAttribute(_T("rotation-duration"), wxEmptyString);

  if (duration.empty() || !duration.ToDouble(&seconds) || (seconds <= 0.0))
    seconds = 15.0;

  return seconds;
}

bool lxGLCanvas::GetPresentationSceneWalkerMode(wxXmlNode * n) {
  wxString value;

  if (n != NULL)
    value = n->GetAttribute(_T("walker-mode"), _T("false"));

  return (value == _T("true")) || (value == _T("1"));
}

bool lxGLCanvas::GetPresentationSceneTransitionView(wxXmlNode * n) {
  wxString value;

  if (n != NULL)
    value = n->GetAttribute(_T("transition-view"), _T("false"));

  return (value == _T("true")) || (value == _T("1"));
}

void lxGLCanvas::SetPresentationWalkerMode(wxXmlNode * n) {
  bool walkerMode = this->GetPresentationSceneWalkerMode(n);

  if (this->m_sCameraWalkMode == walkerMode)
    return;

  this->m_sCameraWalkMode = walkerMode;
  if (this->frame != NULL)
    this->frame->UpdateM2TB();
}

bool lxGLCanvas::StartCameraPresentationAnimation() {
  long count, selected = 0;

  this->m_sCameraAutoRotate = false;
  this->m_sCameraPresentationAnimate = true;
  this->m_sCameraPresentationCounter = 0;
  this->m_sCameraPresentationAppliedScene = -1;
  this->m_sCameraPresentationSWatch.Start();
  this->m_sCameraPresentationStartTime = 0;
  count = this->GetPresentationSceneCount();
  if ((count > 0) && (this->frame != NULL) && (this->frame->m_presentationDlg != NULL))
    selected = this->frame->m_presentationDlg->GetSelection();
  if ((selected < 0) || (selected >= count))
    selected = 0;
  this->m_sCameraPresentationFrom = selected;
  this->m_sCameraPresentationTo = (selected + 1) % (count > 0 ? count : 1);
  if (count > 0) {
    this->SelectPresentationScene(selected);
    wxXmlNode * scene = this->GetPresentationScene(selected);
    this->setup->LoadFromXMLNode(scene);
    this->SetPresentationWalkerMode(scene);
    this->ApplyPresentationScene(selected);
  }
  if ((count > 1) && !this->GetPresentationLoopAnimation() && (selected == count - 1)) {
    this->StopCameraPresentationAnimation();
    this->ForceRefresh();
    return false;
  }
  this->setup->StartCameraMovement();
  this->m_sCameraPresentationStartDir = this->setup->cam_dir;
  this->ForceRefresh();
  return true;
}

void lxGLCanvas::StopCameraPresentationAnimation() {
  this->m_sCameraPresentationAnimate = false;
  if (this->frame != NULL)
    this->frame->UpdateM2TB();
}

bool lxGLCanvas::CameraPresentationAnimate() {
  long count, now, elapsed, rotationDuration, transitionDuration, stepDuration;
  long rotations;
  wxXmlNode * from, * to;
  double t;
  int guard = 0;
  bool loopAnimation;

  if (!this->m_sCameraPresentationAnimate)
    return false;

  count = this->GetPresentationSceneCount();
  if (count < 2)
    return this->CameraPresentationRotate();

  loopAnimation = this->GetPresentationLoopAnimation();
  this->m_sCameraPresentationFrom %= count;
  this->m_sCameraPresentationTo %= count;
  now = this->m_sCameraPresentationSWatch.Time();

  while (guard < count + 1) {
    from = this->GetPresentationScene(this->m_sCameraPresentationFrom);
    to = this->GetPresentationScene(this->m_sCameraPresentationTo);
    rotations = this->GetPresentationSceneRotations(from);
    rotationDuration = long(fabs(double(rotations)) * this->GetPresentationSceneRotationDuration(from) * 1000.0);
    transitionDuration = long(this->GetPresentationSceneDuration(to) * 1000.0);
    if (transitionDuration < 1)
      transitionDuration = 1;
    stepDuration = rotationDuration + transitionDuration;
    elapsed = now - this->m_sCameraPresentationStartTime;
    if (elapsed < stepDuration)
      break;
    this->setup->LoadFromXMLNode(to);
    this->SetPresentationWalkerMode(to);
    this->ApplyPresentationScene(this->m_sCameraPresentationTo);
    this->SelectPresentationScene(this->m_sCameraPresentationTo);
    if (!loopAnimation && (this->m_sCameraPresentationTo == count - 1)) {
      this->StopCameraPresentationAnimation();
      this->ForceRefresh();
      return false;
    }
    this->m_sCameraPresentationFrom = this->m_sCameraPresentationTo;
    this->m_sCameraPresentationTo = this->m_sCameraPresentationTo + 1;
    if (this->m_sCameraPresentationTo >= count)
      this->m_sCameraPresentationTo = 0;
    this->m_sCameraPresentationStartTime += stepDuration;
    guard++;
  }

  from = this->GetPresentationScene(this->m_sCameraPresentationFrom);
  to = this->GetPresentationScene(this->m_sCameraPresentationTo);
  if ((from == NULL) || (to == NULL)) {
    this->StopCameraPresentationAnimation();
    return false;
  }

  rotations = this->GetPresentationSceneRotations(from);
  rotationDuration = long(fabs(double(rotations)) * this->GetPresentationSceneRotationDuration(from) * 1000.0);
  transitionDuration = long(this->GetPresentationSceneDuration(to) * 1000.0);
  if (transitionDuration < 1)
    transitionDuration = 1;
  elapsed = now - this->m_sCameraPresentationStartTime;
  if (elapsed < 0)
    elapsed = 0;
  if (elapsed < rotationDuration) {
    this->setup->LoadFromXMLNode(from);
    this->SetPresentationWalkerMode(from);
    this->ApplyPresentationScene(this->m_sCameraPresentationFrom);
    t = rotationDuration == 0 ? 1.0 : double(elapsed) / double(rotationDuration);
    if (t > 1.0)
      t = 1.0;
    t = t * t * (3.0 - 2.0 * t);
    this->setup->cam_dir += 360.0 * double(rotations) * t;
    while (this->setup->cam_dir >= 360.0)
      this->setup->cam_dir -= 360.0;
    this->setup->UpdatePos();
  } else {
    this->SetPresentationWalkerMode(to);
    this->ApplyPresentationScene(this->m_sCameraPresentationFrom);
    t = double(elapsed - rotationDuration) / double(transitionDuration);
    if (t > 1.0)
      t = 1.0;
    t = lxSetup::AnimationTransitionProgress(
      t,
      this->GetPresentationSceneTransitionView(from),
      this->GetPresentationSceneTransitionView(to));
    this->setup->LoadFromXMLNode(from, to, t, this->GetPresentationSceneWalkerMode(to));
  }

  auto start = this->m_sCameraPresentationSWatch.Time();
  this->ForceRefresh();
  auto render_elapsed = this->m_sCameraPresentationSWatch.Time() - start;
  if (render_elapsed < 10) wxMilliSleep(10 - render_elapsed);
  this->m_sCameraPresentationCounter++;
  return true;
}

bool lxGLCanvas::CameraPresentationRotate() {
  long now, elapsed;
  double t;
  bool loopAnimation;

  if (!this->m_sCameraPresentationAnimate)
    return false;

  this->ApplyPresentationScene(0);
  loopAnimation = this->GetPresentationLoopAnimation();
  now = this->m_sCameraPresentationSWatch.Time();
  elapsed = now - this->m_sCameraPresentationStartTime;
  if (!loopAnimation && (elapsed >= 15000)) {
    this->setup->cam_dir = this->m_sCameraPresentationStartDir + 360.0;
    while (this->setup->cam_dir >= 360.0)
      this->setup->cam_dir -= 360.0;
    this->setup->UpdatePos();
    this->StopCameraPresentationAnimation();
    this->ForceRefresh();
    return false;
  }
  while (elapsed >= 15000) {
    this->m_sCameraPresentationStartTime += 15000;
    elapsed -= 15000;
    this->m_sCameraPresentationStartDir += 360.0;
  }

  if (elapsed < 0)
    elapsed = 0;
  t = double(elapsed) / 15000.0;
  this->setup->cam_dir = this->m_sCameraPresentationStartDir + 360.0 * t;
  while (this->setup->cam_dir >= 360.0)
    this->setup->cam_dir -= 360.0;
  this->setup->UpdatePos();

  auto start = this->m_sCameraPresentationSWatch.Time();
  this->ForceRefresh();
  auto render_elapsed = this->m_sCameraPresentationSWatch.Time() - start;
  if (render_elapsed < 10) wxMilliSleep(10 - render_elapsed);
  this->m_sCameraPresentationCounter++;
  return true;
}


void lxGLCanvas::OnIdle(wxIdleEvent& event)	{

  // fix bug with opening file before everything is initialized
  if (!this->frame->m_fileToOpen.IsEmpty()) {
    wxString fto;
    fto = this->frame->m_fileToOpen;
    this->frame->m_fileToOpen = _T("");
    this->frame->OpenFile(fto);
    return;
  }

  switch (this->m_sMoveLock)	{
    case LXGLCML_PANX:
    case LXGLCML_PANX2Y:
    case LXGLCML_PANY:
      break;		
    default:
      if (this->CameraAutoRotate() || this->CameraPresentationAnimate())
    	  event.RequestMore();
      break;
  }
  
}

void lxGLCanvas::StartBaselineRotation()
{
  this->m_sCameraAutoRotate = true;
  this->m_sCameraAutoRotateCounter = 0;
  this->m_sCameraAutoRotateSWatch.Start();
  const bool started = this->m_baselineTimer.Start(16);
  if (baselineProfileEnabled())
    fprintf(stderr, "LOCH_BASELINE rotation_timer_started=%d\n", started ? 1 : 0);
}

void lxGLCanvas::OnBaselineTimer(wxTimerEvent& WXUNUSED(event))
{
  if (baselineProfileEnabled())
    fprintf(stderr, "LOCH_BASELINE rotation_tick\n");
  this->CameraAutoRotate();
}


void lxGLCanvas::OnMouseDouble(wxMouseEvent& event)
{
  if (event.m_leftDown)
    this->frame->ToggleFullScreen();
}


void lxGLCanvas::OnMouseDown(wxMouseEvent& event)
{
  this->m_lic = 0;
  switch (this->m_sMoveLock) {

    case LXGLCML_ZOOM2ROTATE:
      if (event.RightDown()) {
        if (abs(this->mx - event.GetX()) >= abs(this->my - event.GetY())) {
          this->m_sMoveLock = LXGLCML_ROTATE;
        } else {
          this->m_sMoveLock = LXGLCML_ZOOM;
        }
      }
      break;

    case LXGLCML_PANX2Y:
      if (event.LeftDown()) {
        if (abs(this->mx - event.GetX()) >= abs(this->my - event.GetY())) {
          this->m_sMoveLock = LXGLCML_PANX;
        } else {
          this->m_sMoveLock = LXGLCML_PANY;
        }
      }
      break;

    case LXGLCML_NONE:
      this->mx = event.GetX();
      this->my = event.GetY();
      this->m_sCameraStartAutoRotateAngle = this->m_sCameraAutoRotateAngle;
      this->setup->StartCameraMovement();
      this->m_sMoveSingle = false;
      if (event.LeftDown() && event.ShiftDown()) {
        this->m_sMoveLock = LXGLCML_PANX2Y;
        this->m_sMoveSingle = true;
      } else if (event.LeftDown() && event.ControlDown()) {
        this->m_sMoveLock = LXGLCML_TILT;
        this->m_sMoveSingle = true;
      } else if (event.LeftDown() && this->m_sCameraWalkMode) {
        this->m_sMoveLock = LXGLCML_LOOK;
      } else if (event.LeftDown()) {
        this->m_sMoveLock = LXGLCML_ZOOM2ROTATE;
      } else if (event.RightDown()) {
        this->m_sMoveLock = LXGLCML_PANX2Y;
      } else if (event.MiddleDown() && this->m_sCameraWalkMode) {
        this->m_sMoveLock = LXGLCML_WALK;
      } else if (event.MiddleDown()) {
        this->m_sMoveLock = LXGLCML_TILT;
      }
      break;
  }

  if (this->m_sMoveLock != LXGLCML_NONE) {
    if (!this->HasCapture()) {
      this->CaptureMouse();
    }
  }

}


void lxGLCanvas::OnMouseWheel(wxMouseEvent& event)
{
  if (this->m_sMoveLock == LXGLCML_NONE) {
    this->setup->StartCameraMovement();
    if (this->m_sCameraWalkMode) {
      double steps = double(event.GetWheelRotation()) / double(event.GetWheelDelta());
      this->setup->WalkZoomCamera(pow(1.1, steps));
    } else
      this->setup->TiltCamera(-1.0 * double(event.GetWheelRotation()) / double(event.GetWheelDelta()));
    this->ForceRefresh();
  }
}


void lxGLCanvas::OnMouseMove(wxMouseEvent& event)
{
  double f, ff;
  switch (this->m_sMoveLock) {

    case LXGLCML_ZOOM:
    case LXGLCML_ROTATE:
    case LXGLCML_ZOOM2ROTATE:
      if ((this->m_sMoveLock == LXGLCML_ZOOM) || (this->m_sMoveLock == LXGLCML_ZOOM2ROTATE))
        f = pow(1.4142135623730950488016887242097, double(this->my - event.GetY()) / 20.0);
      else
        f = 1.0;
      if ((!this->m_sCameraLockRotation) && ((this->m_sMoveLock == LXGLCML_ROTATE) || (this->m_sMoveLock == LXGLCML_ZOOM2ROTATE))) {
        ff = double(event.GetX() - this->mx) / 2.0;
      } else {
        ff = 0.0;
      }
      if (this->m_sCameraWalkMode)
        this->setup->WalkCamera(f, ff);
      else
        this->setup->ZoomCamera(f);
      if (this->m_sCameraAutoRotate) {
        this->m_sCameraAutoRotateAngle = this->m_sCameraStartAutoRotateAngle + ff / 50.0;
#ifdef LXWIN32
        if (!this->CameraAutoRotate())
          this->ForceRefresh();
#endif      
      } else {
        if (!this->m_sCameraWalkMode)
          this->setup->RotateCamera(ff);
        this->ForceRefresh();
      }
      break;

    case LXGLCML_PANX:
    case LXGLCML_PANY:
    case LXGLCML_PANX2Y:
      if ((this->m_sMoveLock == LXGLCML_PANX) || (this->m_sMoveLock == LXGLCML_PANX2Y))
        f = double(event.GetX() - this->mx) / double(this->ww);
      else
        f = 0.0;
      if ((this->m_sMoveLock == LXGLCML_PANY) || (this->m_sMoveLock == LXGLCML_PANX2Y))
        ff = double(event.GetY() - this->my) / double(this->wh);
      else
        ff = 0.0;
      this->setup->PanCamera(f, ff);
      this->ForceRefresh();
      break;

    case LXGLCML_TILT:
      if (this->m_sCameraWalkMode)
        this->setup->WalkTiltCamera(double(event.GetY() - this->my) / 2.0);
      else
        this->setup->TiltCamera(double(event.GetY() - this->my) / 2.0);
      if (this->m_sCameraAutoRotate) {
#ifdef LXWIN32
        if (!this->CameraAutoRotate())
          this->ForceRefresh();
#else
        ;        
#endif      
      } else {
        this->ForceRefresh();
      }
      break;

    case LXGLCML_WALK:
      f = pow(1.4142135623730950488016887242097, double(this->my - event.GetY()) / 20.0);
      this->setup->WalkZoomCamera(f);
      this->ForceRefresh();
      break;

    case LXGLCML_LOOK:
      if (this->m_sCameraLockRotation)
        ff = 0.0;
      else
        ff = double(this->mx - event.GetX()) / 4.0;
      this->setup->WalkCamera(1.0, ff, double(this->my - event.GetY()) / 4.0);
      this->ForceRefresh();
      break;
  }

  if (this->m_sMoveLock != LXGLCML_NONE) {
    if (!this->HasCapture()) {
      this->CaptureMouse();
    }
  }


}

void lxGLCanvas::OnKeyPress(wxKeyEvent& event) {
  switch (event.GetKeyCode()) {
    case WXK_ESCAPE:
      if (this->frame->IsFullScreen())
        this->frame->ToggleFullScreen();
      break;
    case WXK_LEFT:
      this->setup->StartCameraMovement();
      if (event.ShiftDown())
        this->setup->PanCamera(-0.02, 0.0);
      else if (this->m_sCameraWalkMode)
        this->setup->WalkRotateCamera(-1.0);
      else
        this->setup->RotateCamera(-1.0);
      this->ForceRefresh();
      break;
    case WXK_RIGHT:
      this->setup->StartCameraMovement();
      if (event.ShiftDown())
        this->setup->PanCamera(0.02, 0.0);
      else if (this->m_sCameraWalkMode)
        this->setup->WalkRotateCamera(1.0);
      else
        this->setup->RotateCamera(1.0);
      this->ForceRefresh();
      break;
    case WXK_UP:
      this->setup->StartCameraMovement();
      if (event.ShiftDown())
        this->setup->PanCamera(0.0, -0.02);
      else if (event.ControlDown()) {
        if (this->m_sCameraWalkMode)
          this->setup->WalkZoomCamera(1.02);
        else
          this->setup->ZoomCamera(1.02);
      } else {
        if (this->m_sCameraWalkMode)
          this->setup->WalkTiltCamera(-1.0);
        else
          this->setup->TiltCamera(-1.0);
      }
      this->ForceRefresh();
      break;
    case WXK_DOWN:
      this->setup->StartCameraMovement();
      if (event.ShiftDown())
        this->setup->PanCamera(0.0, 0.02);
      else if (event.ControlDown()) {
        if (this->m_sCameraWalkMode)
          this->setup->WalkZoomCamera(0.98);
        else
          this->setup->ZoomCamera(0.98);
      } else {
        if (this->m_sCameraWalkMode)
          this->setup->WalkTiltCamera(1.0);
        else
          this->setup->TiltCamera(1.0);
      }
      this->ForceRefresh();
      break;
    default:
      event.Skip();
  }

}


#define lxFNTSH (this->IsRenderingOff() ? (this->m_fntNumericO->pointSize() * this->m_fntNumericO->resolution() / 72.0) : 13.0)
#define lxFNTSW (this->IsRenderingOff() ? (0.55 * lxFNTSH) : 6.0)
#define lxFNTLH (this->IsRenderingOff() ? (this->m_fntTitleO->pointSize() * this->m_fntTitleO->resolution() / 72.0) : 20.0)
#define lxFNTLW (this->IsRenderingOff() ? (0.55 * lxFNTLH) : 10.0)

OGLFT::Face * lxGLCanvas::GetFontNumeric() {
  if (this->IsRenderingOff())
    return this->m_fntNumericO;
  else
    return this->m_fntNumericS;
}

OGLFT::Face * lxGLCanvas::GetFontTitle() {
  if (this->IsRenderingOff())
    return this->m_fntTitleO;
  else
    return this->m_fntTitleS;
}


void lxGLCanvas::SetCamera() {

  double minclip, maxclip, vclip, hclip;
  lxVecLimits ml = this->setup->data_limits.Rotate(this->setup->cam_dir, this->setup->cam_tilt, this->setup->cam_center);

  //printf("\n\n\nCAMERA\n");
  //printf("   dir: %12.2f\n", this->setup->cam_dir);
  //printf("  tilt: %12.2f\n", this->setup->cam_tilt);
  //printf(" ext x: %12.2f%12.2f\n", ml.min.x, ml.max.x);
  //printf("     y: %12.2f%12.2f\n", ml.min.y, ml.max.y);
  //printf("     z: %12.2f%12.2f\n", ml.min.z, ml.max.z);
  //printf("center: %12.2f%12.2f%12.2f\n", lxVecXYZ(this->setup->cam_center));
  //printf("   pos: %12.2f%12.2f%12.2f\n", lxVecXYZ(this->setup->cam_pos));
  //printf("  dist: %12.2f\n", this->setup->cam_dist);

  minclip = this->setup->cam_dist + ml.min.y;
  if (minclip < 0.0) minclip = 1.0;
  minclip = 0.9 * minclip;
  maxclip = this->setup->cam_dist + ml.max.y;
  maxclip = 1.1 * maxclip;
  if (maxclip < minclip) maxclip = minclip + 1.0;
  if (minclip < (maxclip / 100.0)) minclip = maxclip / 100.0;
  if (this->m_sCameraWalkMode)
    minclip = 0.1;

  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  if (this->setup->cam_persp) {
    if (!this->m_isO) {
      gluPerspective(this->setup->cam_lens_vfov, this->setup->cam_width, minclip, maxclip);
    } else {
      if (this->TRCGetContext()) {
        trPerspective(this->TRCGetContext(), this->setup->cam_lens_vfov, this->setup->cam_width, minclip, maxclip);
      } else {
        gluPerspective(this->setup->cam_lens_vfov, this->setup->cam_width, minclip, maxclip);
      }
    }   
  } else {
    vclip = this->setup->cam_dist * this->setup->cam_lens_vfovr;
    hclip = vclip * this->setup->cam_width;
    //printf("x clip: %12.2f%12.2f\n", -hclip, hclip);
    //printf("y clip: %12.2f%12.2f\n", -vclip, vclip);
    if (!this->m_isO) {
      glOrtho(-hclip, hclip, -vclip, vclip, minclip, maxclip);
    } else {
      if (this->TRCGetContext() != NULL) {
        trOrtho(this->TRCGetContext(), -hclip, hclip, -vclip, vclip, minclip, maxclip);
      } else {
        glOrtho(-hclip, hclip, -vclip, vclip, minclip, maxclip);
      }
    } 
  }
  //printf("z clip: %12.2f%12.2f\n", minclip, maxclip);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  lxVec up = lxVec(
    sin(this->setup->cam_tilt / 180.0 * std::numbers::pi) * sin(this->setup->cam_dir / 180.0 * std::numbers::pi),
    sin(this->setup->cam_tilt / 180.0 * std::numbers::pi) * cos(this->setup->cam_dir / 180.0 * std::numbers::pi),
    cos(this->setup->cam_tilt / 180.0 * std::numbers::pi)
    );
  //printf("LOOK FROM: %12.2f%12.2f%12.f\n", lxShiftVecXYZ(this->setup->cam_pos,this->shift));
  //printf("       TO: %12.2f%12.2f%12.f\n", lxShiftVecXYZ(this->setup->cam_center,this->shift));
  //printf("       UP: %12.2f%12.2f%12.f\n", lxVecXYZ(up));  
  if (this->setup->cam_anaglyph) {
    lxVec aRPosShift = (this->setup->cam_anaglyph_left ? -1.0 : 1.0) * (this->setup->cam_anaglyph_eyesep * this->setup->cam_dist) * lxVec(
      -cos(this->setup->cam_dir / 180.0 * std::numbers::pi),
      sin(this->setup->cam_dir / 180.0 * std::numbers::pi),
      0
      );
    gluLookAt(lxShiftVecXYZ(this->setup->cam_pos,this->shift + aRPosShift),
      lxShiftVecXYZ(this->setup->cam_center, this->shift),
      lxVecXYZ(up));
  } else {
    gluLookAt(lxShiftVecXYZ(this->setup->cam_pos,this->shift),
      lxShiftVecXYZ(this->setup->cam_center,this->shift),
      lxVecXYZ(up));
  }

  // Save view coordinates
  glGetDoublev(GL_MODELVIEW_MATRIX, m_camera_modelview);
  glGetDoublev(GL_PROJECTION_MATRIX, m_camera_projection);
  glGetIntegerv(GL_VIEWPORT, m_camera_viewport);

}

static const GLfloat mat0[] = { 0.0, 0.0, 0.0, 1.0};
// static const GLfloat mat1[] = { 1.0, 1.0, 1.0, 1.0};
static const GLfloat mat2[] = { 0.5};
// static const GLfloat mat3[] = { 1.0, 1.0, 1.0, 0.5};

void lxGLCanvas::RenderScrapWalls() {

  GLfloat clr[4];
  clr[0] = 1.0; clr[1] = 1.0; clr[2] = 1.0;
  clr[3] = this->setup->m_walls_opacity;
  glColor4f(1.0,1.0,1.0,this->setup->m_walls_opacity);

  glShadeModel(GL_SMOOTH);
  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
  glEnable(GL_LIGHTING);

  bool useTransparency;
  useTransparency = false;
  if (this->setup->m_walls_transparency && (clr[3] < 1.0)) {
    if (this->m_sTransparencySorting) {
      lxVec viewDir;
      viewDir = this->setup->cam_center - this->setup->cam_pos;
      viewDir.Normalize();
      this->data->allWallsSorted->SetVector(viewDir.x, viewDir.y, viewDir.z);
    }
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    useTransparency = true;
  } else {
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
  }
  glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
  glEnable(GL_COLOR_MATERIAL);
  glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, mat0);
  glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, mat0);
  glMaterialfv(GL_FRONT_AND_BACK, GL_SHININESS, mat2);
  glColorMaterial(GL_FRONT_AND_BACK, GL_DIFFUSE);
  glColor4fv(clr);

#if VTK_MAJOR_VERSION >= 9
  const vtkIdType * cPts;
#else
  vtkIdType * cPts;
#endif
  vtkIdType nPts, xP;
  double * nmv, * ptc, nmvv[3];

  this->data->scrapWallsNormals->Update();

  vtkPolyData * pdt;
  if (useTransparency) {
    if (this->m_sTransparencySorting) {
      this->data->allWallsSorted->Update();
      pdt = this->data->allWallsSorted->GetOutput();
    } else {
      pdt = this->data->allWallsTriangle->GetOutput();
    }
  } else {
    pdt = this->data->allWallsStripped->GetOutput();
  }
  vtkCellArray * tgs = pdt->GetPolys();
  vtkCellArray * tss = pdt->GetStrips();
  vtkDataArray * nms = pdt->GetPointData()->GetNormals();
  bool altitudeColors = (!this->setup->cam_anaglyph) &&
    (this->setup->m_colormd != lxSETUP_COLORMD_DEFAULT) &&
    this->setup->m_colormd_app_walls;
  double innerWallColoring = this->setup->m_inner_walls_coloring;
  if (innerWallColoring < 0.0) innerWallColoring = 0.0;
  if (innerWallColoring > 1.0) innerWallColoring = 1.0;
  bool backFace;

#define draw3vert(N) \
  ptc = pdt->GetPoint(cPts[N]); \
  nmv = nms->GetTuple(cPts[N]); \
  glNormal3f(nmv[0],nmv[1],nmv[2]); \
  if (altitudeColors) { \
  this->data->luTable->GetColor(ptc[2], nmvv); \
  if (backFace) { \
  clr[0] = 1.0 - innerWallColoring + innerWallColoring * nmvv[0]; \
  clr[1] = 1.0 - innerWallColoring + innerWallColoring * nmvv[1]; \
  clr[2] = 1.0 - innerWallColoring + innerWallColoring * nmvv[2]; \
  } else { \
  clr[0] = nmvv[0]; clr[1] = nmvv[1]; clr[2] = nmvv[2]; \
  } \
  glColor4fv(clr); \
  } \
  glVertex3f(lxShiftVecX3(ptc, this->shift));

  glEnable(GL_CULL_FACE);
  for (int face = 0; face < 2; face++) {
    backFace = face == 0;
    if ((backFace && !this->setup->m_render_inner_walls) ||
      (!backFace && !this->setup->m_render_outer_walls))
      continue;
    glCullFace(backFace ? GL_FRONT : GL_BACK);
    if (!altitudeColors) {
      clr[0] = backFace ? 1.0 : 0.61;
      clr[1] = 1.0;
      clr[2] = 1.0;
      glColor4fv(clr);
    }

    tgs->InitTraversal();
    glBegin(GL_TRIANGLES);
    while (tgs->GetNextCell(nPts, cPts) != 0) {
      if (nPts == 3) {
        draw3vert(0);
        draw3vert(1);
        draw3vert(2);
      }
    }
    glEnd();

    tss->InitTraversal();
    while (tss->GetNextCell(nPts, cPts) != 0) {
      glBegin(GL_TRIANGLE_STRIP);
      for(xP = 0; xP < nPts; xP++) {
        draw3vert(xP);
      }
      glEnd();
    }
  }
  glDisable(GL_CULL_FACE);

  glDisable(GL_COLOR_MATERIAL);

}


void lxGLCanvas::RenderSurface() {

  GLfloat clr[4];
  clr[0] = 1.0;
  clr[1] = 1.0;
  clr[2] = 1.0;
  clr[3] = this->setup->m_srf_opacity;

  bool srf_tex = (!this->data->m_textureSurface.image.data.empty()) && (this->setup->m_srf_texture);
  glShadeModel(GL_SMOOTH);
  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
  glColor4f(1.0,1.0,1.0,this->setup->m_srf_opacity);
  bool useTransparency = this->setup->m_srf_transparency && (clr[3] < 1.0);
  if (useTransparency) {
    if (this->m_sTransparencySorting) {
      lxVec viewDir;
      viewDir = this->setup->cam_center - this->setup->cam_pos;
      viewDir.Normalize();
      this->data->surfaceSorted->SetVector(viewDir.x, viewDir.y, viewDir.z);
    }

    glDepthMask(GL_FALSE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
  } else {
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
  }
  glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
  glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, mat0);
  glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, clr);
  glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, mat0);
  glMaterialfv(GL_FRONT_AND_BACK, GL_SHININESS, mat2);
  if (srf_tex) {
    glEnable(GL_TEXTURE_2D);
    glTexEnvf(GL_TEXTURE_ENV,  GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glBindTexture(GL_TEXTURE_2D, this->m_idTexSurface);
  } else {
    glDisable(GL_TEXTURE_2D);
  }

  if (this->setup->m_srf_lighting)
    glEnable(GL_LIGHTING);
  else 
    glDisable(GL_LIGHTING);

#if VTK_MAJOR_VERSION >= 9
  const vtkIdType * cPts;
#else
  vtkIdType * cPts;
#endif
  vtkIdType nPts;
  double * nmv, * ptc;

  vtkPolyData * pdt;
  if (useTransparency && this->m_sTransparencySorting) {
    this->data->surfaceSorted->Update();
    pdt = this->data->surfaceSorted->GetOutput();
  } else {
    pdt = this->data->surfaceTriangle->GetOutput();
  }
  vtkCellArray * tgs = pdt->GetPolys();
  vtkDataArray * nms = pdt->GetPointData()->GetNormals();
  tgs->InitTraversal();
  glBegin(GL_TRIANGLES);
  while (tgs->GetNextCell(nPts, cPts) != 0) {
    if (nPts == 3) {

      //      nmv = this->data->luTable->GetColor(ptc[2]); 
      //      clr[0] = nmv[0]; clr[1] = nmv[1]; clr[2] = nmv[2]; 
      //      glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, clr); 

#undef draw3vert
#define draw3vert(N) \
  ptc = pdt->GetPoint(cPts[N]); \
  nmv = nms->GetTuple(cPts[N]); \
  glNormal3f(nmv[0],nmv[1],nmv[2]); \
  if (srf_tex) \
  glTexCoord2f(\
  (ptc[0] * this->data->m_textureSurface.xx + ptc[1] * this->data->m_textureSurface.xy + this->data->m_textureSurface.dx) / this->data->m_textureSurface.iw, \
  1.0 - (ptc[0] * this->data->m_textureSurface.yx + ptc[1] * this->data->m_textureSurface.yy + this->data->m_textureSurface.dy) / this->data->m_textureSurface.ih); \
  glVertex3f(lxShiftVecX3(ptc, this->shift)); \

      draw3vert(0);
      draw3vert(1);
      draw3vert(2);

    }
  }
  glEnd();

  glDisable(GL_TEXTURE_2D);
}




void lxGLCanvas::RenderCenterline() {
  if (this->IsRenderingOff()) {
    glLineWidth(this->m_renderData->m_imgResolution / 96.0);
  } else {
    glLineWidth(1.0);
  }
  double clrs[3], clrc[3];
  if (this->setup->cam_anaglyph) {
    if ((this->m_renderData != NULL) && (this->m_renderData->m_scaleMode != LXRENDER_FIT_SCREEN) && this->m_renderData->m_imgWhiteBg) {
      clrc[0] = 0.0;clrc[1] = 0.0;clrc[2] = 0.0; 
    } else {
      clrc[0] = 1.0;clrc[1] = 1.0;clrc[2] = 1.0; 
    }
  } else {
    clrc[0] = 0.0;clrc[1] = 1.0;clrc[2] = 1.0; 
  }

  clrs[0] = 0.5; clrs[1] = 0.5; clrs[2] = 0.5; 

  bool prevsurface = false, prevsplay = false;
  lxDataShot * psh;
  lxVec * stv;
  double clr[3], spla, splm;
  unsigned long id, nid;
  nid = this->data->shots.size();
  glColor3f(clrc[0],clrc[1],clrc[2]);
  glBegin(GL_LINES);
  for(id = 0; id < nid; id++) {

    spla = 0.0;
    splm = 1.0;
    psh = &(this->data->shots[id]);
    if (!psh->m_selected)
    	continue;
    if (psh->invisible)
      continue;
    if (psh->splay) {
      if (!this->setup->m_vis_centerline_splay)
        continue;
      if ((this->m_renderData != NULL) && (this->m_renderData->m_imgWhiteBg)) {
        spla = 0.5;
        splm = 0.5;
      } else {
        spla = 0.0;
        splm = 0.5;
      }
    }

    if (psh->duplicate && (!this->setup->m_vis_centerline_duplicate))
      continue;

#define splc(n) (spla + splm * (n))
#define drawLvert(N) \
  stv = &(this->data->stations[N].pos); \
  if ((!psh->surface) && (!this->setup->cam_anaglyph) && (this->setup->m_colormd != lxSETUP_COLORMD_DEFAULT) && (this->setup->m_colormd_app_centerline)) { \
  this->data->luTable->GetColor(stv->z, clr); \
  glColor3f(splc(clr[0]),splc(clr[1]),splc(clr[2])); \
  } \
  glVertex3f(lxShiftVecPXYZ(stv, this->shift));

    if ((psh->surface && this->setup->m_vis_centerline_surface) 
      || ((!psh->surface) && this->setup->m_vis_centerline_cave)) {
        if ((prevsurface != psh->surface) || (prevsplay != psh->splay)) {
          if (psh->surface) {
            glColor3f(splc(clrs[0]),splc(clrs[1]),splc(clrs[2]));
          } else {
            glColor3f(splc(clrc[0]),splc(clrc[1]),splc(clrc[2]));
          }
        }
        drawLvert(psh->from);
        drawLvert(psh->to);
      }

      prevsurface = psh->surface;
      prevsplay = psh->splay;
  } 
  glEnd();

}

void lxGLCanvas::ProjectPoint(double src_x, double src_y, double src_z, GLdouble * x, GLdouble * y, GLdouble * z)
{
   gluProject(src_x, src_y, src_z,
            m_camera_modelview, m_camera_projection, m_camera_viewport,
            x, y, z);
}


void lxGLCanvas::ProjectStations() {
  unsigned long id, nid;
  nid = this->data->stations.size();
  lxDataStation * st;
  for(id = 0; id < nid; id++) {
    st = &(this->data->stations[id]);
    if (!st->m_selected) continue;
    this->ProjectPoint(lxShiftVecPXYZ(&(st->pos), this->shift), &(st->m_screen_x), &(st->m_screen_y), &(st->m_screen_z));
  }
}


void lxGLCanvas::RenderOffList()
{

  if (!(this->setup->m_vis_centerline_fix || 
        this->setup->m_vis_centerline_station || 
        this->setup->m_vis_centerline_entrance))
    return;

  this->ProjectStations();  
  this->SetIndicatorsTransform();

  // Render stations
  unsigned long id, nid;
  nid = this->data->stations.size();
  lxDataStation * st;
  GLdouble x, y, z;
  GLuint fxList, enList, stList;

  glShadeModel(GL_FLAT);
  glDepthMask(GL_TRUE);
  glDisable(GL_LIGHTING);
  glEnable(GL_DEPTH_TEST);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  if (this->IsRenderingOff()) {
    if (this->m_oStList == 0) {
      this->m_oStList = glGenLists(3);
      this->m_oEntList = this->m_oStList + 1;
      this->m_oFixList = this->m_oStList + 2;
    }
    stList = this->m_oStList;
    enList = this->m_oEntList;
    fxList = this->m_oFixList;
  } else {
    if (this->m_sStList == 0) {
      this->m_sStList = glGenLists(3);
      this->m_sEntList = this->m_sStList + 1;
      this->m_sFixList = this->m_sStList + 2;
    }
    stList = this->m_sStList;
    enList = this->m_sEntList;
    fxList = this->m_sFixList;
  }

  glNewList(fxList, GL_COMPILE);
  glColor3f(0.2,0.0,0.0);
  glBegin(GL_TRIANGLE_FAN);
  glVertex3d( 0.0,-2.4,0.0);
  glVertex3d(+2.4, 0.0,0.0);
  glVertex3d( 0.0,+2.4,0.0);
  glVertex3d(-2.4, 0.0,0.0);
  glEnd();
  glColor3f(1.0,0.0,0.0);
  glBegin(GL_LINE_STRIP);
  glVertex3d( 0.0,-2.4,0.0);
  glVertex3d(+2.4, 0.0,0.0);
  glVertex3d( 0.0,+2.4,0.0);
  glVertex3d(-2.4, 0.0,0.0);
  glVertex3d( 0.0,-2.4,0.0);
  glEnd();
  glBegin(GL_LINES);
  glVertex3d( 0.0,-2.4,0.0);
  glVertex3d( 0.0,-3.4,0.0);
  glVertex3d(+2.4, 0.0,0.0);
  glVertex3d(+3.4, 0.0,0.0);
  glVertex3d( 0.0,+2.4,0.0);
  glVertex3d( 0.0,+3.4,0.0);
  glVertex3d(-2.4, 0.0,0.0);
  glVertex3d(-3.4, 0.0,0.0);

  glEnd();
  glEndList();

  glNewList(enList, GL_COMPILE);
  glColor3f(0.0,0.0,0.0); //glColor3f(0.1,0.3,0.1);
  glBegin(GL_TRIANGLE_FAN);
  glVertex3d(-4.4,-4.4,0.0);
  glVertex3d(-4.4, 2.4,0.0);
  glVertex3d(-2.4, 4.4,0.0);
  glVertex3d( 2.4, 4.4,0.0);
  glVertex3d( 4.4, 2.4,0.0);
  glVertex3d( 4.4,-4.4,0.0);
  glEnd();
  glColor3f(0.3,1.0,0.3);
  glBegin(GL_LINE_STRIP);
  glVertex3d(-3.4,-3.4,0.0);
  glVertex3d(-0.4,-3.4,0.0);
  glVertex3d(-3.4,-0.4,0.0);
  glVertex3d(-3.4, 0.4,0.0);
  glVertex3d(-0.4, 3.4,0.0);
  glVertex3d( 0.4, 3.4,0.0);
  glVertex3d( 3.4, 0.4,0.0);
  glVertex3d( 3.4,-0.4,0.0);
  glVertex3d( 0.4,-3.4,0.0);
  glVertex3d( 3.4,-3.4,0.0);
  glEnd();
  glEndList();

  glNewList(stList, GL_COMPILE);
  glColor3f(1.0,1.0,0.0);
  glBegin(GL_LINES);
  glVertex3d(-2.4,   0,0);
  glVertex3d( 2.4,   0,0);
  glVertex3d(   0,-2.4,0);
  glVertex3d(   0,+2.4,0);
  glEnd();
  glEndList();


  if (this->setup->m_vis_centerline_station) {
    for(id = 0; id < nid; id++) {
      st = &(this->data->stations[id]);
      if (st->m_screen_z < 0.0) continue;
      x = (GLdouble)long(st->m_screen_x) + 0.5;
      y = (GLdouble)long(st->m_screen_y) + 0.5;
      z = - st->m_screen_z;
      if (st->m_temporary && (!this->setup->m_vis_centerline_splay))
        continue;
      if (st->m_surface && (!this->setup->m_vis_centerline_surface))
        continue;
      if ((!st->m_surface) && (!this->setup->m_vis_centerline_cave))
        continue;
      glLoadIdentity();
      glTranslated(x, y, z);
      glCallList(stList);
    }
  }

  glDisable(GL_DEPTH_TEST);

  if (this->setup->m_vis_centerline_fix) {
    for(id = 0; id < nid; id++) {
      st = &(this->data->stations[id]);
      if (st->m_fix) {
        if (st->m_screen_z < 0.0) continue;
        x = (GLdouble)long(st->m_screen_x) + 0.5;
        y = (GLdouble)long(st->m_screen_y) + 0.5;
        z = - st->m_screen_z;
        glLoadIdentity();
        glTranslated(x, y, z);
        glCallList(fxList);
      }
    }
  }

  if (this->setup->m_vis_centerline_entrance) {
    for(id = 0; id < nid; id++) {
      st = &(this->data->stations[id]);
      if (st->m_entrance) {
        if (st->m_screen_z < 0.0) continue;
        x = (GLdouble)long(st->m_screen_x) + 0.5;
        y = (GLdouble)long(st->m_screen_y) + 0.5;
        z = - st->m_screen_z;
        glLoadIdentity();
        glTranslated(x, y, z);
        glCallList(enList);
      }
    }
  }

  glLoadIdentity();
  std::string cmnt;
  const char * csurvey;
  std::string strCBar;
  bool show_label;
  this->GetFontNumeric()->setForegroundColor(1.0, 1.0, 0.5, 1.0);
  if (this->setup->m_stlabel_name || this->setup->m_stlabel_comment || this->setup->m_stlabel_altitude || this->setup->m_stlabel_survey) {
    for(id = 0; id < nid; id++) {
      show_label = false;
      st = &(this->data->stations[id]);
      if (st->m_screen_z < 0.0) continue;
      if (st->m_temporary) continue;
      if (this->setup->m_vis_centerline_entrance && st->m_entrance) show_label = true;
      if (this->setup->m_vis_centerline_fix && st->m_fix) show_label = true;
      if (st->m_surface && this->setup->m_vis_centerline_surface && this->setup->m_vis_centerline_station) show_label = true;
      if ((!st->m_surface) && this->setup->m_vis_centerline_cave && this->setup->m_vis_centerline_station) show_label = true;
      if (!show_label) continue;

      // name
      cmnt = "";
      if (this->setup->m_stlabel_name && (strlen(st->m_name) > 0))
        cmnt = st->m_name;

      // survey
      if (this->setup->m_stlabel_survey) {
        csurvey = this->data->surveys[st->m_survey_idx].m_full_name.c_str();
        if (strlen(csurvey) > 0) {
          if (cmnt.length() > 0) cmnt += "@";
          cmnt += csurvey;
        }
      }

      // altitude
      if (this->setup->m_stlabel_altitude) {
        if (this->frame->m_iniUnits == 1) {
          strCBar = fmt::format("{:.0f} ft", st->pos.z / 0.3048);
        } else {
          strCBar = fmt::format("{:.0f} m", st->pos.z);
        }
        if (cmnt.length() > 0) cmnt += ":";
        cmnt += strCBar;
      }

      // comment
      if (this->setup->m_stlabel_comment && (strlen(st->m_comment) > 0)) {
        if (cmnt.length() > 0) cmnt += ":";
        cmnt += st->m_comment;
      }


      x = (GLdouble)long(st->m_screen_x+0.5);
      y = (GLdouble)long(st->m_screen_y+0.5);
      z = - st->m_screen_z;

      if (cmnt.length() > 0) {
        this->GetFontNumeric()->draw(x + 5, y - 0.25 * lxFNTSH, z, wxString(wxConvUTF8.cMB2WX(cmnt.c_str())));
      }
    }
  }

}


void lxGLCanvas::GeomOutline() {

  glBegin(GL_LINE_STRIP);
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(0), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(4), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(0), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(1), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(5), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(1), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(2), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(6), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(2), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(3), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(7), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(3), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(0), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(4), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(5), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(6), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(7), this->shift));
  glVertex3f(lxShiftVecXYZ(this->setup->data_limits.Vertex(4), this->shift));
  glEnd();

}


void lxGLCanvas::RenderAll() {

  if (this->m_isO) {
    if ((this->m_renderData != NULL) && (this->m_renderData->m_scaleMode != LXRENDER_FIT_SCREEN) && this->m_renderData->m_imgWhiteBg)
      glClearColor(1.0, 1.0, 1.0, 0.0);
    else
      glClearColor(0.0, 0.0, 0.0, 0.0);
  } else {
    glClearColor(0.0, 0.0, 0.0, 0.0);
  }
  glClearDepth(1.0);
  if (this->setup->cam_anaglyph)
    glClear(GL_DEPTH_BUFFER_BIT);
  else 
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  // vyrendruje outline
  glDisable(GL_LIGHTING);
  glShadeModel(GL_FLAT);
  glDisable(GL_BLEND);
  glDepthMask(GL_TRUE);
  glEnable(GL_DEPTH_TEST);
  if (this->m_isO) {
    glLineWidth(this->m_renderData->m_scaleMode == LXRENDER_FIT_SCREEN ? 1.0 : this->m_renderData->m_imgResolution / 96.0);
  } else {
    glLineWidth(1.0);
  }
  if (this->setup->cam_anaglyph)
    glColor3f(0.7, 0.7, 0.7);
  else
    glColor3f(1.0, 0.0, 0.0);

  if (this->setup->m_vis_bbox)
    this->GeomOutline();

  glShadeModel(GL_SMOOTH);
  if (this->setup->m_vis_centerline)
    this->RenderCenterline();

  glDisable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  if (this->setup->m_vis_walls)
    this->RenderScrapWalls();  
  glDisable(GL_CULL_FACE);

  if (this->setup->m_vis_surface)
    this->RenderSurface();
  glDepthMask(GL_TRUE);
  glEnable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glShadeModel(GL_FLAT);

}


void lxGLCanvas::OpenGLInit() {
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_LIGHTING);
  glEnable(GL_LIGHT0);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}


void lxGLCanvas::SetIndicatorsTransform()
{
  if (this->m_isO) {
    this->m_indRes = this->m_renderData->m_imgResolution / 25.4; // pixels per mm
    this->m_indLWidth = 0.5;    // line width mm
    if ((this->m_indLWidth * this->m_indRes) < 1.0) {
      this->m_indLWidth = 1.0 / this->m_indRes;    // line width mm
    }
  } else {
    this->m_indRes = 3.7795276 * this->GetContentScaleFactor(); // pixels per mm
    this->m_indLWidth = 1.0 / this->m_indRes;    // line width mm
    glLineWidth(1.0);
  }

  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  if (this->m_isO) {
    trOrtho(this->TRCGetContext(), 0.0, this->m_renderData->m_imgPixW, 0.0, this->m_renderData->m_imgPixH, -1.0, 1.0);
    this->TRCBeginTile();
  } else {
    glOrtho(0.0, this->ww, 0.0, this->wh, 0.0, 1.0);
    //gluOrtho2D(0.0, this->ww, 0.0, this->wh);
  }

  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
}



void lxGLCanvas::RenderInds()
{

  this->SetFontColors();
  if (this->m_isO) {
    this->m_indRes = this->m_renderData->m_imgResolution / 25.4; // pixels per mm
    this->m_indLWidth = 0.5;    // line width mm
    if ((this->m_indLWidth * this->m_indRes) < 1.0) {
      this->m_indLWidth = 1.0 / this->m_indRes;    // line width mm
    }
  } else {
    this->m_indRes = 3.7795276 * this->GetContentScaleFactor(); // pixels per mm
    this->m_indLWidth = 1.0 / this->m_indRes;    // line width mm
    glLineWidth(1.0);
  }

  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  if (this->m_isO) {
    trOrtho(this->TRCGetContext(), 0.0, this->m_renderData->m_imgPixW, 0.0, this->m_renderData->m_imgPixH, -1.0, 1.0);
    this->TRCBeginTile();
  } else {
    gluOrtho2D(0.0, this->ww, 0.0, this->wh);
  }

  glDepthMask(GL_FALSE);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_LIGHTING);
  glShadeModel(GL_FLAT);
  glMatrixMode(GL_MODELVIEW);
  glEnable(GL_BLEND);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

  glLoadIdentity();
  glTranslatef(this->m_indRes * 9.0,  this->m_indRes * 18.0, 0.0);
  this->RenderICompass(5.0);

  glLoadIdentity();
  glTranslatef(this->m_indRes * 28.0, this->m_indRes * 13.0, 0.0);
  this->RenderIClino(8.0);

  glLoadIdentity();
  glTranslatef(this->m_indRes * 34.0, this->m_indRes * 9.0, 0.0);
  this->RenderIScalebar(50.0);

  if ((!this->setup->cam_anaglyph) && (this->setup->m_colormd != lxSETUP_COLORMD_DEFAULT)) {
    glLoadIdentity();
    glTranslatef(this->m_indRes * 4.0, this->m_indRes * 29.0, 0.0);
    this->RenderIDepthbar(40.0);
  }

  glLoadIdentity();
  this->GetFontTitle()->draw(this->m_indRes * 3.0, this->m_indRes * 3.0, this->data->title);
//  if (this->m_isO)
//    this->m_fntTitleO->draw(this->m_indRes * 3.0, this->m_indRes * 3.0, this->data->title);
//  else
//    this->m_fntTitleS->draw(this->m_indRes * 3.0, this->m_indRes * 3.0, this->data->title);

  glDepthMask(GL_TRUE);
  glEnable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
}


#define clrTemplate(AW,AB,NL) {\
  if (this->m_isO) {\
    if (this->setup->cam_anaglyph) {\
       if (this->m_renderData->m_imgWhiteBg)\
         glColor4f AW; \
       else \
         glColor4f AB; \
    } else \
      glColor4f NL; \
  } else { \
  if (this->setup->cam_anaglyph) \
    glColor4f AB; \
  else \
    glColor4f NL; \
  } \
}

#define clrOutCntr() clrTemplate((0.0, 0.0, 0.0, 1.0),(1.0, 1.0, 1.0, 1.0),(0.1, 0.1, 1.0, 1.0)) 
#define clrOutFill() clrTemplate((0.5, 0.5, 0.5, 0.5),(0.5, 0.5, 0.5, 0.5),(0.0, 0.0, 1.0, 0.5))
#define clrIndCntr() clrTemplate((0.0, 0.0, 0.0, 1.0),(1.0, 1.0, 1.0, 1.0),(1.0, 0.0, 0.0, 1.0))
#define clrIndFill() clrTemplate((0.5, 0.5, 0.5, 1.0),(0.5, 0.5, 0.5, 1.0),(1.0, 0.8, 0.0, 1.0))

#define v2r(x,y) glVertex2f(this->m_indRes * (x), this->m_indRes * (y))
#define hlw (this->m_indLWidth / 2.0)


void lxGLCanvas::RenderICompass(double size) {
  int t;

  glPushMatrix();
  glRotatef(this->setup->cam_dir, 0.0, 0.0, 1.0);
  clrOutFill();

  // draw circle aroung
  glBegin(GL_TRIANGLE_FAN);
  for(t = 0; t < 360; t++) {
    v2r(
      (size - hlw) * sin(double(t)/180.0*std::numbers::pi),
      (size - hlw) * cos(double(t)/180.0*std::numbers::pi));
  }
  glEnd();

  clrOutCntr();
  if (this->m_isO) {
    glBegin(GL_TRIANGLE_STRIP);
    for(t = 0; t <= 360; t++) {
      v2r(
        (size - hlw) * sin(double(t)/180.0*std::numbers::pi),
        (size - hlw) * cos(double(t)/180.0*std::numbers::pi));
      v2r(
        (size + hlw) * sin(double(t)/180.0*std::numbers::pi),
        (size + hlw) * cos(double(t)/180.0*std::numbers::pi));
    }
    glEnd();
  } else {
    glBegin(GL_LINE_STRIP);
    for(t = 0; t <= 360; t++) {
      v2r(
        (size - hlw) * sin(double(t)/180.0*std::numbers::pi),
        (size - hlw) * cos(double(t)/180.0*std::numbers::pi));
    }
    glEnd();
  }

  this->RenderILine(0.0, -size - 0.75, 0.0, -size + 1.0);
  this->RenderILine(-size - 0.75, 0.0, -size + 1.0, 0.0);
  this->RenderILine( size - 1.0, 0.0,  size + 0.75, 0.0);

  lxVec a1, a2, a3, a4;

  a1 = lxVec(0.0, size + 1.0, 0.0);
  a2 = a1.Rotated(150.0, 0.0);
  a3 = a1.Rotated(-150.0, 0.0);
  a4 = lxVec(0.0, -0.333 * size, 0.0);

  clrIndFill();
  glBegin(GL_TRIANGLE_STRIP);
  v2r(a2.x, a2.y);
  v2r(a1.x, a1.y);
  v2r(a4.x, a4.y);
  v2r(a3.x, a3.y);
  glEnd();

  clrIndCntr();
  this->RenderILine(a1.x, a1.y, a2.x, a2.y);
  this->RenderILine(a1.x, a1.y, a3.x, a3.y);
  this->RenderILine(a4.x, a4.y, a2.x, a2.y);
  this->RenderILine(a4.x, a4.y, a3.x, a3.y);

  glPopMatrix();

  this->GetFontNumeric()->draw((-2.0) * lxFNTSW, this->m_indRes * (-size - 1.0) - lxFNTSH, wxString::Format(wxString::FromUTF8(_("%03d\xc2\xb0")), int(this->setup->cam_dir)));

}


void lxGLCanvas::RenderIClino(double size)
{

#define awn 0.75
#define awt 1.5
#define aae 0.33
  int t;
  double tilt = this->setup->cam_tilt;
  bool neg = tilt < 0.0;

  glPushMatrix();
  if (neg)
    glTranslatef(0.0, this->m_indRes * size, 0.0);

  clrOutFill();
  if (fabs(tilt) > 0.0) {
    glBegin(GL_TRIANGLE_FAN);
    v2r(0.0, 0.0);
    for(t = 0; t <= 20; t++) {
      v2r(
        (-size) * cos(double(t) * (tilt / 20.0) / 180.0 * std::numbers::pi),
        (size) *  sin(double(t) * (tilt / 20.0) / 180.0 * std::numbers::pi));
    }
    glEnd();
  }

  clrOutCntr();

  if (this->m_isO) {
    glBegin(GL_TRIANGLE_STRIP);
    for(t = 0; t <= 90; t += 5) {
      v2r(
        (-1.0) * (size - hlw) * cos(double(t)/180.0*std::numbers::pi),
        (neg ? -1.0 : 1.0) * (size - hlw) * sin(double(t)/180.0*std::numbers::pi));
      v2r(      
        (-1.0) * (size + hlw) * cos(double(t)/180.0*std::numbers::pi),
        (neg ? -1.0 : 1.0) * (size + hlw) * sin(double(t)/180.0*std::numbers::pi));
    }
    glEnd();
  } else {
    glBegin(GL_LINE_STRIP);
    for(t = 0; t <= 90; t += 5) {
      v2r(
        (-1.0) * (size) * cos(double(t)/180.0*std::numbers::pi),
        (neg ? -1.0 : 1.0) * (size) * sin(double(t)/180.0*std::numbers::pi));
    }
    glEnd();
  }

  this->RenderILine(-size - 1.0, 0.0, 1.0, 0.0);
  this->RenderILine(0.0, (neg ? 1.0 : -1.0), 0.0, (neg ? -size - 1.0 : size + 1.0));
  this->RenderILine(-size, (neg ? 1.0 : -1.0), -size, 0.0);
  this->RenderILine(0.0, (neg ? -size : size), 1.0, (neg ? -size : size));

  glPushMatrix();
  glRotatef(-tilt, 0.0, 0.0, 1.0);

  clrIndFill();
  glBegin(GL_QUADS);
  v2r(-size - 1.0, -awn);
  v2r(-size - 1.0, awn);
  v2r(-aae * size, awn);
  v2r(-aae * size, -awn);
  glEnd();
  glBegin(GL_TRIANGLES);
  v2r(-aae * size, awt);
  v2r(-aae * size, -awt);
  v2r(0.0, 0.0);
  glEnd();

  clrIndCntr();
  this->RenderILine(-size - 1.0, -awn, -size - 1.0, awn);
  this->RenderILine(-size - 1.0, -awn, -aae * size, -awn);
  this->RenderILine(-size - 1.0, awn, -aae * size, awn);
  this->RenderILine(-aae * size, -awn, -aae * size, -awt);
  this->RenderILine(-aae * size,  awn, -aae * size, awt);
  this->RenderILine(-aae * size, -awt, 0.0, 0.0);
  this->RenderILine(-aae * size,  awt, 0.0, 0.0);

  glPopMatrix();
  glPopMatrix();

  this->GetFontNumeric()->draw(this->m_indRes * (-size) / 2.0 - 1.5 * lxFNTSW, this->m_indRes * (-1.0) - lxFNTSH, wxString::Format(wxString::FromUTF8(_("%03d\xc2\xb0")), int(this->setup->cam_tilt)));
}


void lxGLCanvas::RenderIDepthbar(double size)
{

#define dbw 3.0
#define dbtw 0.8
#define dbnc 32

  int t;

  double clv[3], * clr;
  clr = this->data->luTable->GetRange();

  glShadeModel(GL_SMOOTH);
  glBegin(GL_QUAD_STRIP);
  for(t = 0; t <= dbnc; t++) {
    this->data->luTable->GetColor(clr[0] + t / double(dbnc) * (clr[1] - clr[0]), clv);
    glColor4f(clv[0], clv[1], clv[2], 1.0);
    v2r(0.0, double(t) * size / double(dbnc));
    v2r(dbw, double(t) * size / double(dbnc));
  }
  glEnd();
  glShadeModel(GL_FLAT);


  clrOutCntr();
  this->RenderILine(dbw, 0.0, dbw, size);

  std::string strCBar;
  for(t = 0; t <= 10; t++) {
    clrOutCntr();
    this->RenderILine(dbw, double(t) * size / 10.0, dbw + dbtw, double(t) * size / 10.0);
    if (this->frame->m_iniUnits == 1) {
      strCBar = fmt::format("{:.0f} ft", (clr[0] + double(t) / 10.0 * (clr[1] - clr[0])) / 0.3048);
    } else {
      strCBar = fmt::format("{:.0f} m", (clr[0] + double(t) / 10.0 * (clr[1] - clr[0])));
    }
    this->GetFontNumeric()->draw(this->m_indRes * dbw + lxFNTSW, this->m_indRes * (double(t) * size / 10.0) - 0.333 * lxFNTSH, strCBar);
  }

  // Depth-bar title
  this->GetFontNumeric()->draw(0.0, this->m_indRes * (size + 1.0) + 0.5 * lxFNTSH, wxString(_("Altitude")));

}


void lxGLCanvas::RenderIScalebar(double size)
{
#define sbh 2.0
#define sbt 1.5

  // upravime size tak, aby zodpovedala 1.0, 2.5 alebo 5.0
  // nasobku standardnej velkosti

  // pixel -> 1 meter???
  std::string strLen;
  double sblen, scale;
  int sbtest;
  // scale = m / pixel
  scale = 2.0 * this->setup->cam_dist * this->setup->cam_lens_vfovr / 
    (this->m_isO ? this->m_renderData->m_imgPixH : this->wh);


  if (this->frame->m_iniUnits == 1) {

    bool miles;
    miles = false;

    sbtest = int(floor(log((size * this->m_indRes) * scale / 0.3048) / log(pow(10.0,1.0/3.0))));
    sblen = pow(10.0,floor(double(sbtest)/3.0));
    switch (sbtest % 3) {
                case 0: sblen *= 1.0; break;
                case -2: case 1: sblen *= 2.5; break;
                default: sblen *= 5.0; break;
    }
    size = sblen * 0.3048 / scale / this->m_indRes;

    if (sbtest > 12) {
      size *= 1.6;
      miles = true;
      sbtest = int(floor(log((size * this->m_indRes) * scale / 1609.344) / log(pow(10.0,1.0/3.0))));
      if (sbtest < 0) sbtest = 0;
      sblen = pow(10.0,floor(double(sbtest)/3.0));
      switch (sbtest % 3) {
                  case 0: sblen *= 1.0; break;
                  case -2: case 1: sblen *= 2.5; break;
                  default: sblen *= 5.0; break;
      }
      size = sblen * 1609.344 / scale / this->m_indRes;
    }


    if (miles)
      strLen = fmt::format("{:.0f} mi", sblen);
    else if (sblen > 4.0)
      strLen = fmt::format("{:.0f} ft", sblen);
    else
      strLen = fmt::format("{:g} in", 12.0 * sblen);

  } else {

    sbtest = int(floor(log((size * this->m_indRes) * scale) / log(pow(10.0,1.0/3.0))));
    sblen = pow(10.0,floor(double(sbtest)/3.0));
    switch (sbtest % 3) {
                case 0: sblen *= 1.0; break;
                case -2: case 1: sblen *= 2.5; break;
                default: sblen *= 5.0; break;
    }
    size = sblen / scale / this->m_indRes;

    if (sblen >= 10000.0)
      strLen = fmt::format("{:.0f} km", sblen / 1000.0);
    else if (sblen >= 4.0)
      strLen = fmt::format("{:.0f} m", sblen);
    else if (sblen >= 0.01)
      strLen = fmt::format("{:.0f} mm", sblen * 1000.0);
    else
      strLen = fmt::format("{:g} mm", sblen * 1000.0);
  }


  clrOutFill();
  glBegin(GL_QUADS);
  v2r(0.0 * size, 0.0);
  v2r(0.2 * size, 0.0);
  v2r(0.2 * size, sbh);
  v2r(0.0 * size, sbh);
  v2r(0.4 * size, 0.0);
  v2r(0.6 * size, 0.0);
  v2r(0.6 * size, sbh);
  v2r(0.4 * size, sbh);
  v2r(0.8 * size, 0.0);
  v2r(1.0 * size, 0.0);
  v2r(1.0 * size, sbh);
  v2r(0.8 * size, sbh);
  glEnd();


  clrOutCntr();
  this->RenderILine(0.0, 0.0, size, 0.0);
  this->RenderILine(0.0, sbh, size, sbh);
  this->RenderILine(       0.0, 0.0,        0.0, sbh + sbt);
  this->RenderILine(0.1 * size, sbh, 0.1 * size, sbh + sbt/3.0);
  this->RenderILine(0.2 * size, 0.0, 0.2 * size, sbh + sbt/3.0);
  this->RenderILine(0.3 * size, sbh, 0.3 * size, sbh + sbt/3.0);
  this->RenderILine(0.4 * size, 0.0, 0.4 * size, sbh + sbt/3.0);
  this->RenderILine(0.5 * size, sbh, 0.5 * size, sbh + 2.0*sbt/3.0);
  this->RenderILine(0.6 * size, 0.0, 0.6 * size, sbh + sbt/3.0);
  this->RenderILine(0.7 * size, sbh, 0.7 * size, sbh + sbt/3.0);
  this->RenderILine(0.8 * size, 0.0, 0.8 * size, sbh + sbt/3.0);
  this->RenderILine(0.9 * size, sbh, 0.9 * size, sbh + sbt/3.0);
  this->RenderILine(      size, 0.0,       size, sbh + sbt);

  this->GetFontNumeric()->draw(0.5 * size * this->m_indRes - 0.5 * double(strLen.size()) * lxFNTSW, (sbh + sbt + 1.0) * this->m_indRes, strLen);

}


void lxGLCanvas::RenderILine(double fx, double fy, double tx, double ty)
{

  bool rounded;
  if (this->m_isO) rounded = true;
  else rounded = false;

  if (this->m_isO) {
    lxVec n, nr;
    int t;
    n = lxVec(tx, ty, 0.0) - lxVec(fx, fy, 0.0);
    n.Normalize();
    n = hlw * lxVec(n.y, -n.x, n.z);

    glBegin(GL_QUADS);
    v2r(fx + n.x, fy + n.y);
    v2r(tx + n.x, ty + n.y);
    v2r(tx - n.x, ty - n.y);
    v2r(fx - n.x, fy - n.y);
    glEnd();

    if (rounded) {
      glBegin(GL_TRIANGLE_FAN);
      v2r(fx - n.x, fy - n.y);
      for(t = 0; t > -180; t -= 30) {
        nr = n.Rotated(double(t), 0.0);
        v2r(fx + nr.x, fy + nr.y);
      }
      glEnd();

      glBegin(GL_TRIANGLE_FAN);
      v2r(tx - n.x, ty - n.y);
      for(t = 0; t < 180; t += 30) {
        nr = n.Rotated(double(t), 0.0);
        v2r(tx + nr.x, ty + nr.y);
      }
      glEnd();

    }

  } else {

    glBegin(GL_LINES);
    v2r(fx, fy);
    v2r(tx, ty);
    glEnd();

  }
}



void lxGLCanvas::SetFontColors()
{
  if (this->m_isO && this->m_renderData->m_imgWhiteBg) {
    this->GetFontTitle()->setForegroundColor(0.0, 0.0, 0.0, 1.0);
    this->GetFontNumeric()->setForegroundColor(0.0, 0.0, 0.0, 1.0);
  } else {
    if (this->setup->cam_anaglyph) {
      this->GetFontTitle()->setForegroundColor(1.0, 1.0, 1.0, 1.0);
      this->GetFontNumeric()->setForegroundColor(1.0, 1.0, 1.0, 1.0);
    } else {
      this->GetFontTitle()->setForegroundColor(0.0, 0.8, 1.0, 1.0);
      this->GetFontNumeric()->setForegroundColor(0.0, 0.8, 1.0, 1.0);
    }
  }
}


TRcontext * lxGLCanvas::TRCGetContext()
{
  if (this->m_TRC != NULL)
    return this->m_TRC->m_ctx;
  else
    return NULL;
}



void lxGLCanvas::TRCInit(int type, GLint w, GLint h, GLint tw, GLint th)
{
  if (this->m_TRC == NULL) {

    this->m_TRC = new TRC();

    if (th < 64)
      th = 64;
    if (tw < 64)
      tw = 64;

    tw = tw - tw % 8;
    th = th - th % 8;

    TRcontext * ctx = this->m_TRC->m_ctx = trNew();
    GLubyte * buff = this->m_TRC->m_buff = new GLubyte [3 * sizeof(GLubyte) * (type == LXGLCTR_IMAGE ? w : tw) * (type == LXGLCTR_IMAGE ? h : th)];

    this->OpenGLInit();

    trTileSize(ctx, tw, th, LXTRCBORDER);
    trImageSize(ctx, w, h);
    if (type == LXGLCTR_IMAGE)
      trImageBuffer(ctx, GL_RGB, GL_UNSIGNED_BYTE, (GLvoid *) buff);
    else
      trTileBuffer(ctx, GL_RGB, GL_UNSIGNED_BYTE, (GLvoid *) buff);
  }

}

GLint lxGLCanvas::TRCGet(int param)
{
  if (this->m_TRC != NULL)
    return trGet(this->m_TRC->m_ctx, (TRenum) param);
  else
    return -1;
}

GLubyte * lxGLCanvas::TRCGetBuffer()
{
  if (this->m_TRC != NULL)
    return this->m_TRC->m_buff;
  else
    return (GLubyte *) NULL;
}

void lxGLCanvas::TRCDestroy()
{
  if (this->m_TRC != NULL) {
    delete [] this->m_TRC->m_buff;
    trDelete(this->m_TRC->m_ctx);
    delete this->m_TRC;
  }
  this->m_TRC = NULL;
}

void lxGLCanvas::TRCBeginTile()
{
  if (this->m_TRC != NULL) {
    trBeginTile(this->m_TRC->m_ctx);
  }
}

bool lxGLCanvas::TRCEndTile()
{
  if (this->m_TRC != NULL)
    return (trEndTile(this->m_TRC->m_ctx) > 0);
  else
    return false;
}
