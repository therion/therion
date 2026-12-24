/**
 * @file lxGLC.h
 * Loch GL canvas.
 */
  
/* Copyright (C) 2004 Stacho Mudrak
 * 
 * $Date: $
 * $RCSfile: $
 * $Revision: $
 *
 * -------------------------------------------------------------------- 
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301 USA
 * -------------------------------------------------------------------- 
 */

#pragma once

#include "lxMath.h"
#include "lxOGLFT.h"

#include <TR/tr.h>

#include <wx/glcanvas.h>
#include <wx/timer.h>
#include <wx/image.h>
#include <wx/xml/xml.h>
#ifdef LOCH_VTK_BRIDGE
#include <memory>
class lxVTKBridge;
#endif

enum {
  LXGLCML_NONE,
  LXGLCML_ZOOM2ROTATE,
  LXGLCML_ZOOM,
  LXGLCML_ROTATE,
  LXGLCML_TILT,
  LXGLCML_WALK,
  LXGLCML_LOOK,
  LXGLCML_PANX,
  LXGLCML_PANY,
  LXGLCML_PANX2Y,
  LXGLCTR_TILE,
  LXGLCTR_IMAGE
};

class lxGLCanvas: public wxGLCanvas {

  public:
  
    lxVec shift;
    long ww, wh, mx, my;
    struct lxRenderData * m_renderData;
    
    struct lxData * data;
    struct lxSetup * setup;   
    class lxFrame * frame;

    wxGLContext ctx;
#ifdef LOCH_VTK_BRIDGE
    std::unique_ptr<lxVTKBridge> m_vtkBridge;
    bool m_vtkContextChecked = false;
    bool m_vtkContextSuitable = false;
#endif
    wxTimer m_baselineTimer;

    void UpdateContents();
    
    lxGLCanvas(struct lxSetup * stp, struct lxData * dat, 
        wxWindow *parent, wxWindowID id = wxID_ANY,
        const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxDefaultSize,
        long style = 0, const wxString& name = _T("lxGLCanvas") );

    ~lxGLCanvas();

    GLuint m_idTexSurface = 0, m_idTexStation = 0, m_initTextures;

    // screen funkcie a premenne
    GLuint m_sList, m_oList, m_sFixList, m_sEntList, m_sStList,
      m_oFixList, m_oEntList, m_oStList;
    int m_sMoveLock;
    double m_indRes = 0.0, m_indLWidth = 0.0;
    bool m_sInit, m_sInitReset;
    bool m_sMoveSingle = false, m_isO;
    bool m_sTransparencySorting = true;

    // fonty
    FT_Face m_ftFace1 = {}, m_ftFace2 = {}, m_ftFace3 = {};
    OGLFT::Monochrome * m_fntNumericS,
      * m_fntTitleS;
    OGLFT::Filled * m_fntNumericO,
      * m_fntTitleO;

    GLdouble m_camera_modelview[16] = {};
    GLdouble m_camera_projection[16] = {};
    GLint m_camera_viewport[4] = {};

		bool m_sCameraAutoRotate, m_sCameraLockRotation, m_sCameraWalkMode;
    wxStopWatch m_sCameraAutoRotateSWatch;
    long m_sCameraAutoRotateCounter = 0;
    double m_sCameraAutoRotateAngle, m_sCameraStartAutoRotateAngle = 0.0;
    bool m_sCameraPresentationAnimate = false;
    wxStopWatch m_sCameraPresentationSWatch;
    long m_sCameraPresentationCounter = 0;
    long m_sCameraPresentationFrom = 0;
    long m_sCameraPresentationTo = 1;
    long m_sCameraPresentationStartTime = 0;
    long m_sCameraPresentationAppliedScene = -1;
    double m_sCameraPresentationStartDir = 0.0;

    void OnPaint(wxPaintEvent& event);
    void OnSize(wxSizeEvent& event);
    void OnEraseBackground(wxEraseEvent& event);
    void OnEnterWindow(wxMouseEvent& event);
    void OnMouseCaptureLost(wxMouseCaptureLostEvent& event);
    void OnMouseDouble(wxMouseEvent& event);
    void OnMouseDown(wxMouseEvent& event);
    void OnMouseUp(wxMouseEvent& event);
    void OnMouseMove(wxMouseEvent& event);
    void OnMouseWheel(wxMouseEvent& event);
    void OnKeyPress(wxKeyEvent& event);
    void OnIdle(wxIdleEvent& event);
    void OnBaselineTimer(wxTimerEvent& event);
	  void StartBaselineRotation();
		bool CameraAutoRotate();
    bool StartCameraPresentationAnimation();
    void StopCameraPresentationAnimation();
    bool CameraPresentationAnimate();
    bool CameraPresentationRotate();
    long GetPresentationSceneCount();
    wxXmlNode * GetPresentationScene(long index);
    bool GetPresentationLoopAnimation();
    bool GetPresentationSceneChanges();
    void ApplyPresentationScene(long index);
    void SelectPresentationScene(long index);
    double GetPresentationSceneDuration(wxXmlNode * n);
    long GetPresentationSceneRotations(wxXmlNode * n);
    double GetPresentationSceneRotationDuration(wxXmlNode * n);
    bool GetPresentationSceneWalkerMode(wxXmlNode * n);
    bool GetPresentationSceneTransitionView(wxXmlNode * n);
    void SetPresentationWalkerMode(wxXmlNode * n);
     
    void InitializeS();
    void ForceRefresh(bool updateTB = true);
    void UpdateRenderContents();
    void UpdateRenderList();
	  void RenderScreen();
    void SetIndicatorsTransform();
    void ProjectPoint(double src_x, double src_y, double src_z, GLdouble * x, GLdouble * y, GLdouble * z);
    void ProjectStations();
    void RenderOffList();

    // offscreen funkcie a premenne
    struct TRC * m_TRC;

    GLint m_maxTSizeS, m_maxTSizeO;

    void TRCInit(int type, GLint w, GLint h, GLint tw = 0, GLint th = 0);
    TRcontext * TRCGetContext();
    void TRCDestroy();
    GLint TRCGet(int param);
    GLubyte * TRCGetBuffer();
    void TRCBeginTile();
    bool TRCEndTile();

    void SetColorMask();

    long m_lic;

  DECLARE_EVENT_TABLE()
  
    public:

    bool IsRenderingOff();
    OGLFT::Face * GetFontNumeric();
    OGLFT::Face * GetFontTitle();

    void OpenGLInit();
    void SetCamera();
    void RenderAll();
    void SetFontColors();
    void RenderSurface();
    void GeomOutline();
    void RenderCenterline();
    void RenderScrapWalls();
    void RenderInds();
    void RenderICompass(double size);
    void RenderIClino(double size);
    void RenderIScalebar(double size);
    void RenderIDepthbar(double size);
    void RenderILine(double fx, double fy, double tx, double ty);
  
}; // lxGLCanvas


struct TRC {
  TRcontext * m_ctx;
  GLubyte * m_buff;
  TRC() {
    this->m_ctx = NULL;
    this->m_buff = NULL;
  }
};
