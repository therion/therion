/**
 * @file lxGUI.cxx
 * Loch user interface implementation.
 */
  
/* Copyright (C) 2004 Stacho Mudrak
 * 
 * $Date: $
 * $RCSfile: $
 * $Revision: $
 */

#include <wx/utils.h>
#include <wx/filedlg.h>
#include <wx/toolbar.h>
#include <wx/filename.h>
#include <wx/busyinfo.h>
#include <wx/help.h>
#include <wx/html/helpctrl.h>
#include <wx/fs_zip.h>
#include <wx/dnd.h>
#include <wx/display.h>
#include <wx/dialog.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <vtkObject.h>

#ifdef LXLINUX
static long baselineResidentKiB()
{
  FILE * status = fopen("/proc/self/status", "r");
  if (status == nullptr) return -1;
  char line[256];
  long residentKiB = -1;
  while (fgets(line, sizeof(line), status) != nullptr) {
    if (std::strncmp(line, "VmRSS:", 6) == 0) {
      sscanf(line + 6, "%ld", &residentKiB);
      break;
    }
  }
  fclose(status);
  return residentKiB;
}
#endif

#include "lxData.h"
#include "lxGUI.h"
#include "lxSetup.h"
#include "lxRender.h"
#include "lxOptDlg.h"
#include "lxAboutDlg.h"
#include "lxSView.h"
#include "lxSScene.h"
#include "lxSTree.h"
#include "lxSStats.h"
#include "lxPres.h"

#include "icons/open.xpm"
#include "icons/render.xpm"
#include "icons/reload.xpm"
#include "icons/stereo.xpm"
#include "icons/rotation.xpm"
#include "icons/lockrot.xpm"
#include "icons/play.xpm"
#include "icons/walk.xpm"
#include "icons/fit.xpm"
#include "icons/home.xpm"
#include "icons/rendersetup.xpm"
#include "icons/plan.xpm"
#include "icons/profile.xpm"
#include "icons/fullscreen.xpm"
#include "icons/orto.xpm"
#include "icons/camera.xpm"
#include "icons/scene.xpm"
#include "icons/clapperboard.xpm"
#include "icons/viscline.xpm"
#include "icons/vissurface.xpm"
#include "icons/visbbox.xpm"
#include "icons/viswalls.xpm"
#include "icons/visinds.xpm"
#include "icons/visentrance.xpm"
#include "icons/visfix.xpm"
#include "icons/visstation.xpm"
#include "icons/vislabel.xpm"

#ifndef LXGNUMSW
#include "loch.xpm"
#endif


#ifdef __WXGTK3__
# if !(wxUSE_GLCANVAS_EGL-0)
#  include <stdlib.h>

// The GLX-based wxGLCanvas doesn't work under Wayland, and the code
// segfaults: https://github.com/wxWidgets/wxWidgets/issues/17702
//
// Therefore we force X11 unless we're using the EGL-based wxGLCanvas
// (which was added in wxWidgets 3.1.5 and hasn't been backported to
// 3.0.x).
//
// Setting GDK_BACKEND=x11 is the recommended workaround, and it seems to
// work to set it here.  GTK2 doesn't support Wayland, so doesn't need
// this.
struct ForceX11 {
    ForceX11() {
       setenv("GDK_BACKEND", "x11", 1);
    }
};
static ForceX11 forcex11;

# endif
#endif

////////////////////////////////////////////////////////////////////////
// Main frame
////////////////////////////////////////////////////////////////////////

BEGIN_EVENT_TABLE(lxFrame, wxFrame)
    EVT_MENU(wxID_EXIT, lxFrame::OnExit)
    EVT_MENU(LXMENU_CAMERA_ROTCW, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_ROTCCW, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_UPPER, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_LOWER, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_UP, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_DOWN, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_LEFT, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_RIGHT, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_ZOOMIN, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_ZOOMOUT, lxFrame::OnMenuCameraMove)
    EVT_MENU(LXMENU_CAMERA_PERSP, lxFrame::OnAll)
    EVT_MENU(LXMENU_CAMERA_AUTOROTATE, lxFrame::OnAll)
    EVT_MENU(LXMENU_CAMERA_PRESENTATION, lxFrame::OnAll)
    EVT_MENU(LXMENU_CAMERA_PRESENTATION_EXPORT, lxFrame::OnAll)
    EVT_MENU(LXMENU_CAMERA_PRESENTATION_OPTIONS, lxFrame::OnAll)
    EVT_MENU(LXMENU_CAMERA_LOCKROT, lxFrame::OnAll)
    EVT_MENU(LXMENU_CAMERA_WALKMODE, lxFrame::OnAll)
    EVT_MENU(LXMENU_PRESMARK, lxFrame::OnAll)
    EVT_MENU(LXMENU_CAMERA_ORIENT_HOME, lxFrame::OnMenuCameraOrient)
    EVT_MENU(LXMENU_CAMERA_ORIENT_PLAN, lxFrame::OnMenuCameraOrient)
    EVT_MENU(LXMENU_CAMERA_ORIENT_PROFILE, lxFrame::OnMenuCameraOrient)
    EVT_MENU(LXMENU_CAMERA_ORIENT_NORTH, lxFrame::OnMenuCameraOrient)
    EVT_MENU(LXMENU_CAMERA_ORIENT_WEST, lxFrame::OnMenuCameraOrient)
    EVT_MENU(LXMENU_CAMERA_ORIENT_EAST, lxFrame::OnMenuCameraOrient)
    EVT_MENU(LXMENU_CAMERA_ORIENT_SOUTH, lxFrame::OnMenuCameraOrient)
    EVT_MENU(LXMENU_CAMERA_EXTENDS, lxFrame::OnAll)
		EVT_MENU_RANGE(LXMENU_VIEW, LXMENU_VIEWEND, lxFrame::OnAll)
    EVT_MENU(LXMENU_FILE_OPEN, lxFrame::OnAll)
    EVT_MENU_RANGE(wxID_FILE1, wxID_FILE9, lxFrame::OnAll)
    EVT_MENU(LXMENU_FILE_RELOAD, lxFrame::OnAll)
    EVT_MENU(LXMENU_FILE_RENDER, lxFrame::OnAll)
    EVT_MENU(LXMENU_FILE_RENDER_SETUP, lxFrame::OnAll)
    EVT_MENU(LXMENU_FILE_EXPORT, lxFrame::OnAll)
    EVT_MENU(LXMENU_FILE_IMPORT, lxFrame::OnAll)
    EVT_MENU(LXMENU_EXPFIT, lxFrame::OnAll)
    EVT_MENU_RANGE(LXMENU_HELP_CONTENTS, LXMENU_HELP_ABOUT, lxFrame::OnAll)
		EVT_TOOL_RANGE(LXTB, LXTBEND, lxFrame::OnAll)
    EVT_SIZE(lxFrame::OnSize)
    EVT_MOVE(lxFrame::OnMove)
END_EVENT_TABLE()


void try_help_fn(lxApp * app, wxString path, wxString & fileName) {
	wxString fv;
	fv = wxString::Format(path, _T("en"));
	if (wxFileName(fv).FileExists()) fileName = fv;
	fv = wxString::Format(path, app->m_locale.GetCanonicalName().Left(2));
	if (wxFileName(fv).FileExists()) fileName = fv;
	fv = wxString::Format(path, app->m_locale.GetCanonicalName());
	if (wxFileName(fv).FileExists()) fileName = fv;
}


#if wxUSE_DRAG_AND_DROP
class DnDFile : public wxFileDropTarget {

    lxFrame * m_Parent;

  public:
	
    DnDFile(lxFrame *parent) : m_Parent(parent) { }
	
    bool OnDropFiles(wxCoord, wxCoord, const wxArrayString &filenames) override;

};

bool
DnDFile::OnDropFiles(wxCoord, wxCoord, const wxArrayString &filenames)
{
    assert(filenames.GetCount() > 0);
    m_Parent->OpenFile(filenames[0]);
    return TRUE;
}
#endif

lxFrame::lxFrame(class lxApp * app, const wxString& title, const wxPoint& pos,
    const wxSize& size, long style)
    : wxFrame(NULL, wxID_ANY, title, pos, size, style),
    m_modelSetupDlg(NULL), m_statisticsDlg(NULL), m_modelSetupDlgOn(false), m_statisticsDlgOn(false), m_selectionSetupDlg(NULL), m_selectionSetupDlgOn(false),  m_presentationDlg(NULL),  m_presentationDlgOn(false),
    m_viewpointSetupDlg(NULL), m_viewpointSetupDlgOn(false)
{

//    // Give it an icon
#ifdef LXGNUMSW
    this->SetIcon(wxIcon(_T("LOCHICON")));
#else
		this->SetIcon(wxIcon(loch_xpm));
#endif

    this->m_app = app;
    this->data = new lxData;
    this->setup = new lxSetup(data);

    this->m_fileToOpen = _T("");

    this->m_renderData = new lxRenderData();
    this->m_fileName = _("noname");

    this->m_fileConfig = new wxFileConfig(_T("loch"));
    this->m_fileHistory = new wxFileHistory;

    this->m_pres = new wxXmlDocument();

    this->m_helpController = new wxHtmlHelpController;


    wxString hlpFName = _T("");

    try_help_fn(this->m_app, this->m_app->m_path.GetPath() + _T("/help/%s/loch.htb"), hlpFName);
    try_help_fn(this->m_app, this->m_app->m_path.GetPath() + _T("/doc/help/%s/loch.htb"), hlpFName);
#ifdef LXLINUX
    try_help_fn(this->m_app, _T("/usr/local/share/doc/therion-viewer/help/%s/loch.htb"), hlpFName);
    try_help_fn(this->m_app, _T("/usr/share/doc/therion-viewer/help/%s/loch.htb"), hlpFName);
#endif
    if (hlpFName.Length() == 0) hlpFName=_T("help/en/loch");
    this->m_helpController->Initialize(hlpFName);

    

    this->m_fileConfig->Read(_T("startup_dir"), &this->m_iniDirectory, wxEmptyString);
    this->m_fileConfig->Read(_T("startup_dir_last"), &this->m_fileDir, ::wxGetCwd());
    this->m_fileConfig->Read(_T("units"), &this->m_iniUnits, LXUNITS_METRIC);

    if (this->m_iniDirectory.Length() > 0) {
      this->m_fileDir = this->m_iniDirectory;
    }

    this->m_fileConfig->Read(_T("stereo_channels_last"), &this->m_iniStereoGlassesLast, 0);
    this->m_fileConfig->Read(_T("stereo_channels"), &this->m_iniStereoGlasses, 8);

    if (this->m_iniStereoGlasses == 8) 
      this->setup->cam_anaglyph_glasses = this->m_iniStereoGlassesLast;
    else 
      this->setup->cam_anaglyph_glasses = this->m_iniStereoGlasses;

    this->m_fileConfig->Read(_T("wall_extra"), &this->m_iniWallsInterpolate, LXWALLS_INTERP_NONE);




    this->m_toolBar = CreateToolBar();
		this->m_toolBar->AddTool(LXTB_OPEN, _("Open"), wxBitmap(open_xpm), _("Open file"));
		this->m_toolBar->AddTool(LXTB_RELOAD, _("Reload"), wxBitmap(reload_xpm),  _("Reload file"));
		this->m_toolBar->AddSeparator();		
		this->m_toolBar->AddTool(LXTB_RENDER, _("Render"), wxBitmap(render_xpm),  _("Render to file"));
		this->m_toolBar->AddTool(LXTB_RENDER_SETUP, _("Rendering setup"), wxBitmap(rendersetup_xpm),  _("Rendering setup"));
		this->m_toolBar->AddSeparator();		
    this->m_toolBar->AddTool(LXTB_ROTATION, _("Rotation"), wxBitmap(rotation_xpm), _("Rotation"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_LOCKROT, _("Lock rotation"), wxBitmap(lockrot_xpm), _("Lock rotation"), wxITEM_CHECK);
    this->m_toolBar->AddTool(LXTB_PRESENTATION, _("Play animation"), wxBitmap(play_xpm), _("Play animation"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_PERSP, _("Ortho"), wxBitmap(orto_xpm), _("Orthogonal view"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_STEREO, _("Stereo"), wxBitmap(stereo_xpm), _("Stereo mode"), wxITEM_CHECK);
    this->m_toolBar->AddTool(LXTB_WALKMODE, _("Walker mode"), wxBitmap(walk_xpm), _("Walker mode"), wxITEM_CHECK);
		this->m_toolBar->AddSeparator();		
		this->m_toolBar->AddTool(LXMENU_CAMERA_ORIENT_PLAN, _("Plan"), wxBitmap(plan_xpm),  _("Plan view"));
		this->m_toolBar->AddTool(LXMENU_CAMERA_ORIENT_PROFILE, _("Profile"), wxBitmap(profile_xpm),  _("Profile view"));
		this->m_toolBar->AddTool(LXTB_FIT, _("Fit zoom"), wxBitmap(fit_xpm),  _("Zoom to fit"));
		this->m_toolBar->AddTool(LXMENU_CAMERA_ORIENT_HOME, _("Reset"), wxBitmap(home_xpm), _("Reset viewpoint"));
		this->m_toolBar->AddSeparator();		
		this->m_toolBar->AddTool(LXTB_VISENTRANCE, _("Entrances"), wxBitmap(visentrance_xpm), _("Show entrances"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_VISFIX, _("Fixed stations"), wxBitmap(visfix_xpm), _("Show fixed stations"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_VISSTATION, _("All stations"), wxBitmap(visstation_xpm), _("Show all stations"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_VISLABEL, _("Labels"), wxBitmap(vislabel_xpm), _("Toggle station labeling"));
		this->m_toolBar->AddSeparator();		
		this->m_toolBar->AddTool(LXTB_VISCENTERLINE, _("Centerline"), wxBitmap(viscline_xpm), _("Show centerline"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_VISWALLS, _("Walls"), wxBitmap(viswalls_xpm), _("Show walls"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_VISSURFACE, _("Surface"), wxBitmap(vissurface_xpm), _("Show surface"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_VISBBOX, _("Bounding box"), wxBitmap(visbbox_xpm), _("Show bounding box"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_VISINDS, _("Indicators"), wxBitmap(visinds_xpm), _("Show indicators"), wxITEM_CHECK);
		this->m_toolBar->AddSeparator();		
		this->m_toolBar->AddTool(LXTB_VIEWSTP, _("Camera setup"), wxBitmap(camera_xpm), _("Camera setup"), wxITEM_CHECK);
		this->m_toolBar->AddTool(LXTB_SCENESTP, _("Scene setup"), wxBitmap(scene_xpm), _("Scene setup"), wxITEM_CHECK);
    this->m_toolBar->AddTool(LXTB_PRESENTDLG, _("Animation"), wxBitmap(clapperboard_xpm), _("Animation"), wxITEM_CHECK);
		this->m_toolBar->AddSeparator();		
		this->m_toolBar->AddTool(LXTB_FULLSCREEN, _("Full screen"), wxBitmap(fullscreen_xpm), _("Full screen"), wxITEM_CHECK);
		this->m_toolBar->Realize();


    // Make a menubar
    wxMenu *fileMenu = new wxMenu;
    fileMenu->Append(LXMENU_FILE_OPEN, _("&Open...\tCtrl+O"));
    fileMenu->Append(LXMENU_FILE_RELOAD, _("&Reload\tCtrl+R"));
    fileMenu->AppendSeparator();
    fileMenu->Append(LXMENU_FILE_RENDER, _("&Render to file\tCtrl+P"));
    fileMenu->Append(LXMENU_FILE_RENDER_SETUP, _("Rendering &setup..."));
    fileMenu->AppendSeparator();
    fileMenu->Append(LXMENU_FILE_IMPORT, _("&Import...\tCtrl+I"));
    fileMenu->Append(LXMENU_FILE_EXPORT, _("&Export...\tCtrl+X"));
    fileMenu->AppendSeparator();
    fileMenu->Append(wxID_EXIT, _("E&xit\tCtrl+Q"));
    this->m_fileHistory->UseMenu(fileMenu);
    this->m_fileHistory->Load(*this->m_fileConfig);

    wxMenu *cameraAdjustMenu = new wxMenu;
    cameraAdjustMenu->Append(LXMENU_CAMERA_ROTCW, _("Rotate left\tRight"));
    cameraAdjustMenu->Append(LXMENU_CAMERA_ROTCCW, _("Rotate right\tLeft"));
    cameraAdjustMenu->AppendSeparator();
    cameraAdjustMenu->Append(LXMENU_CAMERA_UPPER, _("Upper viewpoint\tDown"));
    cameraAdjustMenu->Append(LXMENU_CAMERA_LOWER, _("Lower viewpoint\tUp"));
    cameraAdjustMenu->AppendSeparator();
    cameraAdjustMenu->Append(LXMENU_CAMERA_UP, _("Move up\tShift+Down"));
    cameraAdjustMenu->Append(LXMENU_CAMERA_DOWN, _("Move down\tShift+Up"));
    cameraAdjustMenu->Append(LXMENU_CAMERA_LEFT, _("Move left\tShift+Right"));
    cameraAdjustMenu->Append(LXMENU_CAMERA_RIGHT, _("Move right\tShift+Left"));
    cameraAdjustMenu->AppendSeparator();
    cameraAdjustMenu->Append(LXMENU_CAMERA_ZOOMIN, _("Zoom in\tCtrl+Up"));
    cameraAdjustMenu->Append(LXMENU_CAMERA_ZOOMOUT, _("Zoom out\tCtrl+Down"));
    cameraAdjustMenu->Append(LXMENU_CAMERA_EXTENDS,_("Zoom to fit\tSpace"));

    wxMenu *cameraOrientMenu = new wxMenu;
    cameraOrientMenu->Append(LXMENU_CAMERA_ORIENT_PLAN,_("&Plan"));
    cameraOrientMenu->Append(LXMENU_CAMERA_ORIENT_PROFILE,_("Pro&file"));
    cameraOrientMenu->AppendSeparator();
    cameraOrientMenu->Append(LXMENU_CAMERA_ORIENT_NORTH, _("&North"));
    cameraOrientMenu->Append(LXMENU_CAMERA_ORIENT_WEST, _("&West"));
    cameraOrientMenu->Append(LXMENU_CAMERA_ORIENT_EAST, _("&East"));
    cameraOrientMenu->Append(LXMENU_CAMERA_ORIENT_SOUTH, _("&South"));
    cameraOrientMenu->AppendSeparator();
    cameraOrientMenu->Append(LXMENU_CAMERA_ORIENT_HOME,_("&Reset"));
		this->m_viewpointMenu = cameraOrientMenu;

    this->m_toolMenu = new wxMenu;
    this->m_toolMenu->AppendCheckItem(LXMENU_CAMERA_AUTOROTATE, _("Rotation"));
    this->m_toolMenu->AppendCheckItem(LXMENU_CAMERA_LOCKROT, _("Lock rotation"));
    this->m_toolMenu->AppendSeparator();
    this->m_toolMenu->AppendCheckItem(LXMENU_CAMERA_PRESENTATION, _("Play animation"));
    this->m_toolMenu->Append(LXMENU_PRESMARK, _("Mark view"));
    this->m_toolMenu->AppendCheckItem(LXMENU_CAMERA_WALKMODE, _("Walker mode"));
    this->m_toolMenu->AppendSeparator();
    this->m_toolMenu->AppendCheckItem(LXMENU_VIEW_VIEWPOINTSTP, _("Camera"));
    this->m_toolMenu->AppendCheckItem(LXMENU_VIEW_MODELSTP, _("Scene"));
    this->m_toolMenu->AppendCheckItem(LXMENU_VIEW_PRESENTDLG, _("Animation"));
    
    wxMenu *viewMenu = new wxMenu;
    viewMenu->Append(LXMENU_CAMERA_ADJUST, _("Action"), cameraAdjustMenu);
    viewMenu->AppendCheckItem(LXMENU_CAMERA_AUTOROTATE, _("Rotation"));
    viewMenu->AppendCheckItem(LXMENU_CAMERA_PRESENTATION, _("Animation"));
    viewMenu->AppendCheckItem(LXMENU_CAMERA_LOCKROT, _("Lock rotation"));
    viewMenu->Append(LXMENU_CAMERA_ORIENT, _("Orientation"), cameraOrientMenu);
    viewMenu->AppendCheckItem(LXMENU_CAMERA_PERSP, _("Orthogonal"));
    viewMenu->AppendSeparator();
    viewMenu->Append(LXMENU_VIEW_FULLSCREEN, _("Full screen\tF11"));
    viewMenu->Append(LXMENU_EXPFIT, _("&Size..."));

    wxMenu *winMenu = new wxMenu;
    winMenu->AppendCheckItem(LXMENU_VIEW_VIEWPOINTSTP, _("&Camera"));
    winMenu->AppendCheckItem(LXMENU_VIEW_MODELSTP, _("&Scene"));
    winMenu->AppendCheckItem(LXMENU_VIEW_SELECTIONSTP, _("&Selection"));
    winMenu->AppendCheckItem(LXMENU_VIEW_SURVEYSTATS, _("&Survey statistics"));
    winMenu->AppendSeparator();
    winMenu->AppendCheckItem(LXMENU_VIEW_PRESENTDLG, _("&Animation"));
    winMenu->Append(LXMENU_CAMERA_PRESENTATION_EXPORT, _("Animation export..."));
    winMenu->Append(LXMENU_CAMERA_PRESENTATION_OPTIONS, _("Animation options..."));
    winMenu->AppendSeparator();
    winMenu->Append(LXMENU_TOOLS_OPTIONS, _("&Options..."));

    wxMenu * hlpMenu = new wxMenu;
    hlpMenu->Append(LXMENU_HELP_CONTENTS, _("&Contents...\tF1"));
    hlpMenu->Append(LXMENU_HELP_CONTROL, _("&Control"));
    hlpMenu->Append(LXMENU_HELP_RENDERING, _("&Rendering"));
    hlpMenu->Append(LXMENU_HELP_BUGS, _("&Bugs"));
    hlpMenu->AppendSeparator();
    hlpMenu->Append(LXMENU_HELP_ABOUT, _("&About..."));
    
    m_menuBar = new wxMenuBar;
    m_menuBar->Append(fileMenu, _("&File"));
    m_menuBar->Append(viewMenu, _("&View"));
    m_menuBar->Append(winMenu, _("&Tools"));
    m_menuBar->Append(hlpMenu, _("&Help"));

    this->SetMenuBar(m_menuBar);

    this->canvas = new lxGLCanvas(this->setup, this->data, this, wxID_ANY, 
      wxDefaultPosition, wxDefaultSize);  
    

    this->canvas->frame = this;
    
    wxBoxSizer * ms = new wxBoxSizer(wxVERTICAL);
    ms->SetMinSize(192, 128);
    ms->Add(this->canvas, 1, wxEXPAND, 0);

    SetSizer(ms);
    ms->SetSizeHints(this);
    this->SetPosition(pos);
    this->SetSize(size);

    this->m_modelSetupDlg = new lxModelSetupDlg(this);
    this->m_statisticsDlg = new lxSurveyStatsDlg(this);
    this->m_modelSetupDlgOn = false;
    this->m_statisticsDlgOn = false;

    this->m_selectionSetupDlg = new lxModelTreeDlg(this);
    this->m_presentationDlg = new lxPresentDlg(this);
    this->m_selectionSetupDlgOn = false;
    this->m_presentationDlgOn = false;
    wxSize csize = this->GetClientSize();

#ifdef __WXMSW__
    lxTBoxPos::m_fsOffset = size.y - csize.y;
    this->m_selectionSetupDlg->m_toolBoxPosition.Set(0, size.x - csize.x, size.y - csize.y);
    this->m_presentationDlg->m_toolBoxPosition.Set(0, size.x - csize.x, size.y - csize.y);
#else		
    wxSize tbsize = this->m_toolBar->GetSize();
    lxTBoxPos::m_fsOffset = size.y - csize.y + tbsize.y;
    this->m_selectionSetupDlg->m_toolBoxPosition.Set(0, size.x - csize.x, size.y - csize.y + tbsize.y);
#endif		

    this->m_viewpointSetupDlg = new lxViewpointSetupDlg(this);
#ifdef __WXMSW__
    this->m_viewpointSetupDlg->m_toolBoxPosition.Set(1, size.x - csize.x, size.y - csize.y);
#else		
    tbsize = this->m_toolBar->GetSize();
    this->m_viewpointSetupDlg->m_toolBoxPosition.Set(1, size.x - csize.x, size.y - csize.y + tbsize.y);
#endif		
    this->m_viewpointSetupDlgOn = false;

		this->UpdateM2TB();

#if wxUSE_DRAG_AND_DROP
    SetDropTarget(new DnDFile(this));
#endif

		// Show the frame
    this->Show(true);
}


void lxFrame::OnExit( wxCommandEvent& WXUNUSED(event) )
{
    // true is to force the frame to close
    Close(true);
}



lxFrame::~lxFrame()
{
  this->m_fileHistory->Save(*this->m_fileConfig);
  this->m_fileConfig->Write(_T("startup_dir"), this->m_iniDirectory);
  this->m_fileConfig->Write(_T("startup_dir_last"), this->m_fileDir);
  this->m_fileConfig->Write(_T("units"), this->m_iniUnits);
  this->m_fileConfig->Write(_T("stereo_channels_last"), this->m_iniStereoGlassesLast);
  this->m_fileConfig->Write(_T("stereo_channels"), this->m_iniStereoGlasses);
  this->m_fileConfig->Write(_T("wall_extra"), this->m_iniWallsInterpolate);

#ifdef LXVCPPMSW
	SetToolBar(NULL);
#endif
  delete this->m_fileHistory;
  delete this->m_fileConfig;
  delete this->m_toolMenu;
  delete this->setup;
  delete this->data;
  delete this->m_renderData;
  delete this->m_helpController;
  delete this->m_pres;
}


void lxFrame::OnMenuCameraMove(wxCommandEvent& event){
  wxKeyEvent ke;
  ke.m_keyCode = 0;
  ke.m_shiftDown = false;
  ke.m_controlDown = false;
  switch (event.GetId()) {
    case LXMENU_CAMERA_ROTCW:
      ke.m_keyCode = WXK_RIGHT;
      break;
    case LXMENU_CAMERA_ROTCCW:
      ke.m_keyCode = WXK_LEFT;
      break;
    case LXMENU_CAMERA_UPPER:
      ke.m_keyCode = WXK_DOWN;
      break;
    case LXMENU_CAMERA_LOWER:
      ke.m_keyCode = WXK_UP;
      break;
    case LXMENU_CAMERA_UP:
      ke.m_keyCode = WXK_DOWN;
      ke.m_shiftDown = true;
      break;
    case LXMENU_CAMERA_DOWN:
      ke.m_keyCode = WXK_UP;
      ke.m_shiftDown = true;
      break;
    case LXMENU_CAMERA_LEFT:
      ke.m_keyCode = WXK_RIGHT;
      ke.m_shiftDown = true;
      break;
    case LXMENU_CAMERA_RIGHT:
      ke.m_keyCode = WXK_LEFT;
      ke.m_shiftDown = true;
      break;
    case LXMENU_CAMERA_ZOOMIN:
      ke.m_keyCode = WXK_UP;
      ke.m_controlDown = true;
      break;
    case LXMENU_CAMERA_ZOOMOUT:
      ke.m_keyCode = WXK_DOWN;
      ke.m_controlDown = true;
      break;
  }
  if (ke.GetKeyCode() != 0)
    this->canvas->OnKeyPress(ke);
}


void lxFrame::OnMenuCameraOrient(wxCommandEvent& event) {
  switch (event.GetId()) {
    case LXMENU_CAMERA_ORIENT_HOME:
      this->setup->cam_tilt = 90.0;
      this->setup->cam_dir = 0.0;
      this->setup->ResetCamera();
      break;
    case LXMENU_CAMERA_ORIENT_PLAN:
      this->setup->cam_tilt = 90.0;
      this->setup->UpdatePos();
      break;
    case LXMENU_CAMERA_ORIENT_PROFILE:
      this->setup->cam_tilt = 0.0;
      this->setup->UpdatePos();
      break;
    case LXMENU_CAMERA_ORIENT_NORTH:
      this->setup->cam_dir = 0.0;
      this->setup->UpdatePos();
      break;
    case LXMENU_CAMERA_ORIENT_EAST:
      this->setup->cam_dir = 90.0;
      this->setup->UpdatePos();
      break;
    case LXMENU_CAMERA_ORIENT_SOUTH:
      this->setup->cam_dir = 180.0;
      this->setup->UpdatePos();
      break;
    case LXMENU_CAMERA_ORIENT_WEST:
      this->setup->cam_dir = 270.0;
      this->setup->UpdatePos();
      break;
  }
  this->canvas->ForceRefresh();
}


void lxFrame::ToggleFullScreen() {
  this->ShowFullScreen(!this->IsFullScreen());
	this->UpdateM2TB();
}


int lxFrame::GetFileType(wxString fName) {
#define matchtype(w,t) if (fName.EndsWith(wxString(_T(w)))) return t;
  matchtype(".lox",1);
  matchtype(".LOX",1);
  matchtype(".plt",2);
  matchtype(".PLT",2);
  matchtype(".3d",3);
  matchtype(".3D",3);
  return 1;
}

void lxFrame::DetectFileType()
{
  if (this->m_fileType == 0) {
    this->m_fileType = this->GetFileType(this->m_fileName);
  }
}




void lxFrame::OnAll(wxCommandEvent& event)
{
  switch (event.GetId()) {

    case LXMENU_HELP_CONTENTS:
      this->m_helpController->DisplayContents();
      break;

    case LXMENU_EXPFIT:
      this->ResizeCanvas();
      break;

    case LXMENU_HELP_CONTROL:
      this->m_helpController->DisplaySection(_T("Control"));
      break;

    case LXMENU_HELP_RENDERING:
      this->m_helpController->DisplaySection(_T("Rendering"));
      break;

    case LXMENU_HELP_BUGS:
      this->m_helpController->DisplaySection(_T("Bugs"));
      break;

    case LXMENU_HELP_ABOUT:
      lxShowAboutDialog(this);
      break;

		case LXTB_VIEWPOINT:
      lxSize = this->m_toolBar->GetSize();
      lxPoint = wxGetMousePosition() - this->GetPosition();
#ifdef __WXMSW__
			this->PopupMenu(this->m_viewpointMenu, lxPoint.x - 8, lxSize.y);
#else
			this->PopupMenu(this->m_viewpointMenu, lxPoint.x - 8, 0);
#endif			
      this->m_toolBar->ToggleTool(LXTB_VIEWPOINT, false);
			break;

		case LXTB_LOCKROT:
		case LXMENU_CAMERA_LOCKROT:
			this->ToggleRotLock();
			break;

    case LXTB_WALKMODE:
    case LXMENU_CAMERA_WALKMODE:
      this->ToggleWalkMode();
      break;

    case LXTB_PRESENTATION:
    case LXMENU_CAMERA_PRESENTATION:
      this->TogglePresentationAnimation();
      break;

    case LXMENU_CAMERA_PRESENTATION_EXPORT:
      this->m_presentationDlg->ExportPresentation();
      break;

    case LXMENU_CAMERA_PRESENTATION_OPTIONS:
      this->m_presentationDlg->EditOptions();
      break;

    case LXMENU_PRESMARK:
      this->m_presentationDlg->MarkCurrentView();
      break;

		case LXTB_FULLSCREEN:
    case LXMENU_VIEW_FULLSCREEN:
      this->ToggleFullScreen();
      break;
		
		case LXTB_STEREO:
      this->ToggleStereo();
      break;
		
		case LXTB_VIEWSTP:
      this->ToggleViewpointSetup();
      break;
		
		case LXTB_SCENESTP:
      this->ToggleModelSetup();
      break;

    case LXTB_PRESENTDLG:
      this->TogglePresentationDlg();
      break;

    case LXMENU_TOOLS_OPTIONS:
      lxShowOptionsDialog(this);
      break;


    case wxID_FILE1:
    case wxID_FILE2:
    case wxID_FILE3:
    case wxID_FILE4:
    case wxID_FILE5:
    case wxID_FILE6:
    case wxID_FILE7:
    case wxID_FILE8:
    case wxID_FILE9: 
      this->m_fileName = this->m_fileHistory->GetHistoryFile(event.GetId() - wxID_FILE1);
      this->m_fileDir = wxFileName(this->m_fileName).GetPath();
      this->m_fileType = 0;
      this->DetectFileType();
      this->ReloadData();
      this->setup->ResetCamera();
      if (const char * rotate = std::getenv("LOCH_BASELINE_AUTOROTATE");
          rotate != nullptr && std::strcmp(rotate, "1") == 0) {
        this->canvas->StartBaselineRotation();
      }
      this->canvas->ForceRefresh();
      break;

    case LXMENU_FILE_EXPORT:
      {
        wxFileDialog dialog
                 (
                    this,
                    _("Export"),
                    wxEmptyString,
                    wxEmptyString,
                    _("VTK file (*.vtk)|*.vtk|Loch file (*.lox)|*.lox|PLY file (*.ply)|*.ply"),
                    wxFD_SAVE | wxFD_OVERWRITE_PROMPT
                  );

       dialog.SetDirectory(this->m_fileDir);
			 dialog.CentreOnParent();

       if (dialog.ShowModal() == wxID_OK) {
          switch (dialog.GetFilterIndex()) {
            case 0:
              this->data->ExportVTK(dialog.GetPath());
              break;
            case 1:
              this->data->m_input.ExportLOX(dialog.GetPath().mbc_str());
              break;
            case 2:
              this->data->ExportPLY(dialog.GetPath());
              break;
          }
          this->canvas->ForceRefresh();
        }
      }
      break;

		case LXTB_OPEN:
    case LXMENU_FILE_OPEN:
    case LXMENU_FILE_IMPORT:
      {
        wxFileDialog dialog
                 (
                    this,
                    _("Open"),
                    wxEmptyString,
                    wxEmptyString,
                    _("All supported files (*.lox;*.plt;*.3d)|*.lox;*.plt;*.3d|Loch files (*.lox)|*.lox|Compass PLT files (*.plt)|*.plt|Survex 3D files (*.3d)|*.3d")
                  );
       dialog.SetDirectory(this->m_fileDir);
			 dialog.CentreOnParent();
       
       if (dialog.ShowModal() == wxID_OK) {
         if (event.GetId() == LXMENU_FILE_IMPORT) {
            this->ImportFile(dialog.GetPath(), this->GetFileType(dialog.GetPath()));
          } else {
            this->m_fileName = dialog.GetPath();
            this->m_fileDir  = dialog.GetDirectory();
            this->m_fileType = 0;
            this->DetectFileType();
            this->ReloadData();
            this->setup->ResetCamera();
          }
          this->canvas->ForceRefresh();
        }
      }
      break;
      
		case LXTB_RELOAD:
    case LXMENU_FILE_RELOAD:
      this->ReloadData();
      this->canvas->ForceRefresh();
      break;
      
		case LXTB_RENDER_SETUP:
    case LXMENU_FILE_RENDER_SETUP:
      this->m_renderData->Configure(this, this->canvas);
      break;

		case LXTB_RENDER:
    case LXMENU_FILE_RENDER:
      this->m_renderData->Render(this, this->canvas);
      break;

		case LXTB_ROTATION:
		case LXMENU_CAMERA_AUTOROTATE:
			this->ToggleRotation();
			break;

		case LXTB_PERSP:
		case LXMENU_CAMERA_PERSP:
			this->TogglePerspective();
			break;

		case LXTB_FIT:
		case LXMENU_CAMERA_EXTENDS:
		  this->setup->ResetCamera();
		  this->canvas->ForceRefresh();
			break;

    case LXMENU_VIEW_MODELSTP:
      this->ToggleModelSetup();
      break;

    case LXMENU_VIEW_SURVEYSTATS:
      this->ToggleSurveyStats();
      break;

    case LXMENU_VIEW_SELECTIONSTP:
      this->ToggleSelectionSetup();
      break;

    case LXMENU_VIEW_PRESENTDLG:
      this->TogglePresentationDlg();
      break;

    case LXMENU_VIEW_VIEWPOINTSTP:
      this->ToggleViewpointSetup();
      break;

    case LXTB_VISENTRANCE:
      this->ToggleVisibilityCenterlineEntrance();
      break;

    case LXTB_VISFIX:
      this->ToggleVisibilityCenterlineFix();
      break;

    case LXTB_VISSTATION:
      this->ToggleVisibilityCenterlineStation();
      break;

    case LXTB_VISLABEL:
      {
        int cmode = 0;
        if (this->setup->m_stlabel_comment) cmode = 1;
        if (this->setup->m_stlabel_name) cmode = 2;
        if (this->setup->m_stlabel_name && this->setup->m_stlabel_survey) cmode = 3;
        if (this->setup->m_stlabel_altitude) cmode = 4;
        cmode = (cmode + 1) % 5;
        this->setup->m_stlabel_comment = false;
        this->setup->m_stlabel_name = false;
        this->setup->m_stlabel_survey = false;
        this->setup->m_stlabel_altitude = false;
        switch (cmode) {
          case 1:
            this->setup->m_stlabel_comment = true;
            break;
          case 2:
            this->setup->m_stlabel_name = true;
            break;
          case 3:
            this->setup->m_stlabel_name = true;
            this->setup->m_stlabel_survey = true;
            break;
          case 4:
            this->setup->m_stlabel_altitude = true;
            break;
        }
        this->canvas->UpdateRenderList();
        this->canvas->ForceRefresh();
        this->UpdateM2TB();
      }
      break;

    case LXTB_VISBBOX:
      this->ToggleVisibilityBBox();
      break;

    case LXTB_VISCENTERLINE:
      this->ToggleVisibilityCenterline();
      break;

    case LXTB_VISWALLS:
      this->ToggleVisibilityWalls();
      break;

    case LXTB_VISSURFACE:
      this->ToggleVisibilitySurface();
      break;

    case LXTB_VISINDS:
      this->ToggleVisibilityIndicators();
      break;

    default:
      event.Skip();
  }
}


void lxFrame::OnSize(wxSizeEvent& event)
{

  wxFrame::OnSize(event);
  if (this->m_viewpointSetupDlg != NULL) {
    this->m_viewpointSetupDlg->m_toolBoxPosition.Restore();
  }
  if (this->m_modelSetupDlg != NULL) {
    this->m_modelSetupDlg->m_toolBoxPosition.Restore();
  }
  if (this->m_statisticsDlg != NULL) {
    this->m_statisticsDlg->m_toolBoxPosition.Restore();
  }
  if (this->m_selectionSetupDlg != NULL) {
    this->m_selectionSetupDlg->m_toolBoxPosition.Restore();
  }
  if (this->m_presentationDlg != NULL) {
    this->m_presentationDlg->m_toolBoxPosition.Restore();
  }

}

void lxFrame::OnMove(wxMoveEvent& event)
{
  if ((event.GetPosition().x > 0) || (event.GetPosition().y > 0)) {
    if (this->m_viewpointSetupDlg != NULL) {
      this->m_viewpointSetupDlg->m_toolBoxPosition.Restore();
    }
    if (this->m_modelSetupDlg != NULL) {
      this->m_modelSetupDlg->m_toolBoxPosition.Restore();
    }
    if (this->m_statisticsDlg != NULL) {
      this->m_statisticsDlg->m_toolBoxPosition.Restore();
    }
    if (this->m_selectionSetupDlg != NULL) {
      this->m_selectionSetupDlg->m_toolBoxPosition.Restore();
    }
    if (this->m_presentationDlg != NULL) {
      this->m_presentationDlg->m_toolBoxPosition.Restore();
    }
  }
}


void lxFrame::UpdateM2TB() {
  
	// perspective
	this->m_menuBar->Check(LXMENU_CAMERA_PERSP, !this->setup->cam_persp);    
	this->m_menuBar->Check(LXMENU_VIEW_MODELSTP, this->m_modelSetupDlgOn);    
	this->m_menuBar->Check(LXMENU_VIEW_VIEWPOINTSTP, this->m_viewpointSetupDlgOn);    
	this->m_menuBar->Check(LXMENU_VIEW_SELECTIONSTP, this->m_selectionSetupDlgOn);    
	this->m_menuBar->Check(LXMENU_VIEW_SURVEYSTATS, this->m_statisticsDlgOn);
	this->m_menuBar->Check(LXMENU_VIEW_PRESENTDLG, this->m_presentationDlgOn);    
	this->m_toolBar->ToggleTool(LXTB_PERSP, !this->setup->cam_persp); 

  // visibility
	this->m_toolBar->ToggleTool(LXTB_VISCENTERLINE, this->setup->m_vis_centerline); 
	this->m_toolBar->ToggleTool(LXTB_VISWALLS, this->setup->m_vis_walls); 
	this->m_toolBar->ToggleTool(LXTB_VISSURFACE, this->setup->m_vis_surface); 
	this->m_toolBar->ToggleTool(LXTB_VISBBOX, this->setup->m_vis_bbox); 
	this->m_toolBar->ToggleTool(LXTB_VISINDS, this->setup->m_vis_indicators);

  this->m_toolBar->ToggleTool(LXTB_VISENTRANCE, this->setup->m_vis_centerline_entrance);
  this->m_toolBar->ToggleTool(LXTB_VISFIX, this->setup->m_vis_centerline_fix);
  this->m_toolBar->ToggleTool(LXTB_VISSTATION, this->setup->m_vis_centerline_station);

	// rotation
	this->m_menuBar->Check(LXMENU_CAMERA_AUTOROTATE, this->canvas->m_sCameraAutoRotate);
  this->m_toolMenu->Check(LXMENU_CAMERA_AUTOROTATE, this->canvas->m_sCameraAutoRotate);
	this->m_toolBar->ToggleTool(LXTB_ROTATION, this->canvas->m_sCameraAutoRotate); 

  // presentation animation
  this->m_menuBar->Check(LXMENU_CAMERA_PRESENTATION, this->canvas->m_sCameraPresentationAnimate);
  this->m_toolMenu->Check(LXMENU_CAMERA_PRESENTATION, this->canvas->m_sCameraPresentationAnimate);
  this->m_toolBar->ToggleTool(LXTB_PRESENTATION, this->canvas->m_sCameraPresentationAnimate);

	// lock rotation
	this->m_menuBar->Check(LXMENU_CAMERA_LOCKROT, this->canvas->m_sCameraLockRotation);
  this->m_toolMenu->Check(LXMENU_CAMERA_LOCKROT, this->canvas->m_sCameraLockRotation);
	this->m_toolBar->ToggleTool(LXTB_LOCKROT, this->canvas->m_sCameraLockRotation); 	

  // stereo
  this->m_toolBar->ToggleTool(LXTB_STEREO, this->setup->cam_anaglyph); 

  // walking
  this->m_toolBar->ToggleTool(LXTB_WALKMODE, this->canvas->m_sCameraWalkMode);
  this->m_toolMenu->Check(LXMENU_CAMERA_WALKMODE, this->canvas->m_sCameraWalkMode);

  // dialogs
  this->m_toolBar->ToggleTool(LXTB_VIEWSTP, this->m_viewpointSetupDlgOn); 
  this->m_toolMenu->Check(LXMENU_VIEW_VIEWPOINTSTP, this->m_viewpointSetupDlgOn); 
	this->m_toolBar->ToggleTool(LXTB_SCENESTP, this->m_modelSetupDlgOn); 
  this->m_toolMenu->Check(LXMENU_VIEW_MODELSTP, this->m_modelSetupDlgOn); 
  this->m_toolBar->ToggleTool(LXTB_PRESENTDLG, this->m_presentationDlgOn);
  this->m_toolMenu->Check(LXMENU_VIEW_PRESENTDLG, this->m_presentationDlgOn);
  if (this->m_presentationDlg != NULL)
    this->m_presentationDlg->UpdateControls();
  // TODO: Tree button
  // this->m_toolMenu->Check(LXMENU_VIEW_SELECTIONSTP, this->m_selectionSetupDlgOn); 

	// full screen	
	this->m_toolBar->ToggleTool(LXTB_FULLSCREEN, this->IsFullScreen());
#ifdef LXLINUX	
	this->m_toolBar->Show(!this->IsFullScreen());
#endif	

  this->SetupUpdate();
	
}


void lxFrame::TogglePerspective() {
  this->setup->cam_persp = !this->setup->cam_persp;
  this->canvas->ForceRefresh();
	this->UpdateM2TB();
}

void lxFrame::ResizeCanvas() {
  wxDialog dlg(this, wxID_ANY, _("Size"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
  wxBoxSizer * dialogSizer = new wxBoxSizer(wxVERTICAL);
  wxFlexGridSizer * fieldSizer = new wxFlexGridSizer(2, 2, lxBORDER, lxBORDER);
  wxSize currentCanvasSize = this->canvas->GetClientSize();
  wxTextCtrl * widthTextCtrl = new wxTextCtrl(&dlg, wxID_ANY, wxString::Format(_T("%d"), currentCanvasSize.GetWidth() > 0 ? currentCanvasSize.GetWidth() : 1920));
  wxTextCtrl * heightTextCtrl = new wxTextCtrl(&dlg, wxID_ANY, wxString::Format(_T("%d"), currentCanvasSize.GetHeight() > 0 ? currentCanvasSize.GetHeight() : 1080));
  long width, height;

  fieldSizer->Add(new wxStaticText(&dlg, wxID_ANY, _("Width")), 0, wxALIGN_CENTER_VERTICAL);
  fieldSizer->Add(widthTextCtrl, 1, wxEXPAND);
  fieldSizer->Add(new wxStaticText(&dlg, wxID_ANY, _("Height")), 0, wxALIGN_CENTER_VERTICAL);
  fieldSizer->Add(heightTextCtrl, 1, wxEXPAND);
  fieldSizer->AddGrowableCol(1);

  dialogSizer->Add(fieldSizer, 1, wxALL | wxEXPAND, lxBORDER);
  dialogSizer->Add(dlg.CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, lxBORDER);
  dlg.SetSizer(dialogSizer);
  dialogSizer->SetSizeHints(&dlg);

  while (dlg.ShowModal() == wxID_OK) {
    if (widthTextCtrl->GetValue().ToLong(&width) && heightTextCtrl->GetValue().ToLong(&height) && (width > 0) && (height > 0))
      break;

    wxMessageDialog msg(&dlg, _("Width and height must be positive numbers."), _("Warning"), wxOK | wxICON_EXCLAMATION | wxCENTRE);
    msg.ShowModal();
  }

  if (!widthTextCtrl->GetValue().ToLong(&width) || !heightTextCtrl->GetValue().ToLong(&height) || (width <= 0) || (height <= 0))
    return;

  if (this->IsMaximized())
    this->Maximize(false);

  wxSize frameSize = this->GetSize();
  wxSize canvasSize = this->canvas->GetClientSize();
  this->SetSize(frameSize.GetWidth() + int(width) - canvasSize.GetWidth(), frameSize.GetHeight() + int(height) - canvasSize.GetHeight());
  this->Layout();
  this->canvas->ForceRefresh();
}

#define  lxFrameToggle(proc,item) void lxFrame::Toggle##proc() { \
  this->setup->item = !this->setup->item; \
  this->canvas->UpdateContents(); \
  this->UpdateM2TB(); \
}


#define  lxFrameFastToggle(proc,item) void lxFrame::Toggle##proc() { \
  this->setup->item = !this->setup->item; \
  this->canvas->UpdateRenderList(); \
  this->canvas->ForceRefresh(); \
  this->UpdateM2TB(); \
}


#define  lxFrameFastSet(proc,item) void lxFrame::Set##proc(int value) { \
  this->setup->item = value; \
  this->canvas->UpdateRenderList(); \
  this->canvas->ForceRefresh(); \
  this->UpdateM2TB(); \
}

lxFrameToggle(VisibilityCenterline, m_vis_centerline)
lxFrameToggle(VisibilityCenterlineCave, m_vis_centerline_cave)
lxFrameToggle(VisibilityCenterlineSurface, m_vis_centerline_surface)
lxFrameToggle(VisibilityCenterlineSplay, m_vis_centerline_splay)
lxFrameToggle(VisibilityCenterlineDuplicate, m_vis_centerline_duplicate)
lxFrameToggle(VisibilityCenterlineFix, m_vis_centerline_fix)
lxFrameToggle(VisibilityCenterlineEntrance, m_vis_centerline_entrance)
lxFrameToggle(VisibilityCenterlineStation, m_vis_centerline_station)
lxFrameToggle(VisibilityWalls, m_vis_walls)
lxFrameToggle(VisibilitySurface, m_vis_surface)
lxFrameToggle(VisibilityLabels, m_vis_labels)
lxFrameToggle(VisibilityBBox, m_vis_bbox)
lxFrameToggle(VisibilityGrid, m_vis_grid)
lxFrameToggle(VisibilityIndicators, m_vis_indicators)
lxFrameToggle(VisibilityStLabelName, m_stlabel_name)
lxFrameToggle(VisibilityStLabelComment, m_stlabel_comment)
lxFrameToggle(VisibilityStLabelAltitude, m_stlabel_altitude)
lxFrameToggle(VisibilityStLabelSurvey, m_stlabel_survey)

lxFrameFastSet(ColorMode, m_colormd) 

lxFrameFastToggle(ColorsApplyCenterline, m_colormd_app_centerline)
lxFrameFastToggle(ColorsApplyWalls, m_colormd_app_walls)

lxFrameToggle(WallsTransparency, m_walls_transparency)
lxFrameFastToggle(RenderOuterWalls, m_render_outer_walls)
lxFrameFastToggle(RenderInnerWalls, m_render_inner_walls)

lxFrameToggle(SurfaceLighting, m_srf_lighting)
lxFrameToggle(SurfaceTransparency, m_srf_transparency)

void lxFrame::ToggleSurfaceTexture() { 
  this->setup->m_srf_texture = !this->setup->m_srf_texture;
  this->setup->m_srf_lighting = !this->setup->m_srf_texture;
  this->canvas->UpdateContents();
  this->UpdateM2TB(); 
}


void lxFrame::ToggleStereo() {
  this->setup->cam_anaglyph = !this->setup->cam_anaglyph;
  this->canvas->SetFontColors();
  this->canvas->UpdateRenderContents();
  this->canvas->UpdateRenderList();
  this->canvas->ForceRefresh();
  this->UpdateM2TB();
}



void lxFrame::ToggleStereoBW() {
  this->setup->cam_anaglyph_bw = !this->setup->cam_anaglyph_bw;
  this->canvas->UpdateRenderContents();
  this->canvas->UpdateRenderList();
  this->canvas->ForceRefresh();
  this->UpdateM2TB();
}


void lxFrame::ToggleRotation() {
	this->canvas->m_sCameraAutoRotate = !this->canvas->m_sCameraAutoRotate;
  if (this->canvas->m_sCameraAutoRotate) {
    this->canvas->StopCameraPresentationAnimation();
    this->canvas->m_sCameraAutoRotateCounter = 0;
    this->canvas->m_sCameraAutoRotateSWatch.Start();
    this->setup->StartCameraMovement();
  } else {
    dynamic_cast<wxStaticText*>(this->m_viewpointSetupDlg->FindWindow(LXVSTP_RENSPEED))->SetLabel(_T(""));
  }
	this->UpdateM2TB();
}

void lxFrame::TogglePresentationAnimation() {
  if (this->canvas->m_sCameraPresentationAnimate) {
    this->canvas->StopCameraPresentationAnimation();
    dynamic_cast<wxStaticText*>(this->m_viewpointSetupDlg->FindWindow(LXVSTP_RENSPEED))->SetLabel(_T(""));
  } else {
    this->canvas->m_sCameraAutoRotate = false;
    this->canvas->StartCameraPresentationAnimation();
  }
  this->UpdateM2TB();
}

void lxFrame::ToggleRotLock() {
	this->canvas->m_sCameraLockRotation = !this->canvas->m_sCameraLockRotation;
	this->UpdateM2TB();
}

void lxFrame::ToggleWalkMode() {
  this->canvas->m_sCameraWalkMode = !this->canvas->m_sCameraWalkMode;
  this->UpdateM2TB();
}


void lxFrame::ToggleModelSetup()
{
  if (this->m_modelSetupDlgOn) {
    this->m_modelSetupDlg->m_toolBoxPosition.Save();
    this->m_modelSetupDlg->Show(false);
  } else {
    this->m_modelSetupDlg->m_toolBoxPosition.Restore();
    this->m_modelSetupDlg->Show(true);
  }
  this->m_modelSetupDlgOn = !this->m_modelSetupDlgOn;
	this->UpdateM2TB();
}


void lxFrame::ToggleSurveyStats()
{
  if (this->m_statisticsDlgOn) {
    this->m_statisticsDlg->m_toolBoxPosition.Save();
    this->m_statisticsDlg->Show(false);
  } else {
    this->m_statisticsDlg->m_toolBoxPosition.Restore();
    this->m_statisticsDlg->Show(true);
  }
  this->m_statisticsDlgOn = !this->m_statisticsDlgOn;
  this->UpdateM2TB();
}


void lxFrame::ToggleSelectionSetup()
{
  if (this->m_selectionSetupDlgOn) {
    this->m_selectionSetupDlg->m_toolBoxPosition.Save();
    this->m_selectionSetupDlg->Show(false);
  } else {
    this->m_selectionSetupDlg->m_toolBoxPosition.Restore();
    this->m_selectionSetupDlg->Show(true);
  }
  this->m_selectionSetupDlgOn = !this->m_selectionSetupDlgOn;
	this->UpdateM2TB();
}


void lxFrame::TogglePresentationDlg()
{
  if (this->m_presentationDlgOn) {
    this->m_presentationDlg->m_toolBoxPosition.Save();
    this->m_presentationDlg->Show(false);
  } else {
    this->m_presentationDlg->m_toolBoxPosition.Restore();
    this->m_presentationDlg->Show(true);
  }
  this->m_presentationDlgOn = !this->m_presentationDlgOn;
  this->UpdateM2TB();
}


void lxFrame::ToggleViewpointSetup()
{
  if (this->m_viewpointSetupDlgOn) {
    this->m_viewpointSetupDlg->m_toolBoxPosition.Save();
    this->m_viewpointSetupDlg->Show(false);
  } else {
    this->m_viewpointSetupDlg->m_toolBoxPosition.Restore();
    this->m_viewpointSetupDlg->Show(true);
  }
  this->m_viewpointSetupDlgOn = !this->m_viewpointSetupDlgOn;
	this->UpdateM2TB();
}



void lxFrame::SetupUpdate()
{
  if (this->m_viewpointSetupDlgOn)
    this->m_viewpointSetupDlg->LoadSetup();
  if (this->m_modelSetupDlgOn)
    this->m_modelSetupDlg->LoadSetup();
}


void lxFrame::SetupApply()
{
}


void lxFrame::ImportFile(wxString fName, int fType)
{
  if (fType == 0) fType = this->GetFileType(fName);
  this->LoadData(fName, fType);
}


void lxFrame::LoadData(wxString fName, int fType) {
  {
  wxBusyInfo info(_("Building 3D model, please wait..."));
  wxWindowDisabler disableAll;
  wxTheApp->Yield();
  switch (fType) {
    case 1:
      this->data->m_input.ImportLOX(fName.mbc_str());
      break;
    case 2:
      this->data->m_input.ImportPLT(fName.mbc_str());
      break;
    case 3:
      this->data->m_input.Import3D(fName.mbc_str());
      break;
    default:
      this->data->m_input.m_error = "unable to detect file format";
      break;
  }
  wxTheApp->Yield();
  switch (this->m_iniWallsInterpolate) {
    case LXWALLS_INTERP_ALL_ONLY:
      if (!this->data->m_input.HasAnyWalls())
        this->data->m_input.InterpolateMissingLRUD();
      break;
    case LXWALLS_INTERP_MISSING:
      this->data->m_input.InterpolateMissingLRUD();
      break;
  }
  const auto rebuildStart = std::chrono::steady_clock::now();
  this->data->Rebuild();
  if (const char * profile = std::getenv("LOCH_BASELINE_PROFILE");
      profile != nullptr && std::strcmp(profile, "1") == 0) {
    const double rebuildMs = std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - rebuildStart).count();
    fprintf(stderr, "LOCH_BASELINE rebuild_ms=%.3f\n", rebuildMs);
  }
  if (const char * preset = std::getenv("LOCH_BASELINE_PRESET")) {
    if (std::strcmp(preset, "dense-labels") == 0) {
      this->setup->m_vis_centerline_station = true;
      this->setup->m_stlabel_name = true;
    } else if (std::strcmp(preset, "rabbit-opaque") == 0 ||
               std::strcmp(preset, "rabbit-transparent") == 0 ||
               std::strcmp(preset, "rabbit-stereo") == 0) {
      const bool transparent = std::strcmp(preset, "rabbit-transparent") == 0;
      this->setup->m_vis_walls = true;
      this->setup->m_vis_surface = true;
      this->setup->m_srf_texture = true;
      this->setup->m_walls_transparency = transparent;
      this->setup->m_srf_transparency = transparent;
      this->setup->m_walls_opacity = transparent ? 0.5 : 1.0;
      this->setup->m_srf_opacity = transparent ? 0.5 : 1.0;
      this->setup->cam_anaglyph = std::strcmp(preset, "rabbit-stereo") == 0;
    }
  }
  if (const char * stereoMode = std::getenv("LOCH_BASELINE_STEREO_MODE"))
    this->setup->cam_anaglyph_glasses = std::max(0, std::min(7, std::atoi(stereoMode)));
  if (const char * stereoBw = std::getenv("LOCH_BASELINE_STEREO_BW"))
    this->setup->cam_anaglyph_bw = std::strcmp(stereoBw, "1") == 0;
  if (const char * orthographic = std::getenv("LOCH_BASELINE_ORTHO"))
    this->setup->cam_persp = std::strcmp(orthographic, "1") != 0;
  if (const char * units = std::getenv("LOCH_BASELINE_UNITS"))
    this->m_iniUnits = std::strcmp(units, "imperial") == 0 ? LXUNITS_IMPERIAL : LXUNITS_METRIC;
  wxTheApp->Yield();
  this->canvas->UpdateRenderContents();
  wxTheApp->Yield();
  this->canvas->UpdateRenderList();
  }
  // We need to have disengaged the wxWindowDisabler here or else we get an
  // assertion failure for the wxMessageBox.
  if (this->data->m_input.m_error.length() > 0) {
    if (const char * profile = std::getenv("LOCH_BASELINE_PROFILE");
        profile != nullptr && std::strcmp(profile, "1") == 0)
      fprintf(stderr, "LOCH_BASELINE input_error=%s\n", this->data->m_input.m_error.c_str());
    wxMessageBox(_("Error reading input file"), _("Error"), wxICON_ERROR | wxOK);
  } else {
    this->m_fileHistory->AddFileToHistory(this->m_fileName);
  }
}


void lxFrame::ReloadData()
{
  this->canvas->Refresh(false);
  this->data->m_input.Clear();
  this->LoadData(this->m_fileName, this->m_fileType);
  this->m_modelSetupDlg->InitSetup();
  this->m_selectionSetupDlg->LoadData();
  this->m_statisticsDlg->LoadData();
}




////////////////////////////////////////////////////////////////////////
// Application
////////////////////////////////////////////////////////////////////////

IMPLEMENT_APP(lxApp)

bool lxApp::OnInit()
{
    m_locale.Init(wxLANGUAGE_DEFAULT, wxLOCALE_LOAD_DEFAULT);
    
#ifdef LXWIN32
    m_locale.AddCatalogLookupPathPrefix("locale");
#endif
    m_locale.AddCatalog(wxT("loch"));
    m_path = wxFileName(this->argv[0]);

#ifdef LOCH_VTK_BRIDGE
    const char* vtkTrace = std::getenv("LOCH_VTK_TRACE");
    if (vtkTrace != nullptr && std::strcmp(vtkTrace, "1") == 0) {
      vtkObject::GlobalWarningDisplayOn();
      std::fprintf(stderr, "LOCH_VTK startup\n");
    } else
#endif
      vtkObject::GlobalWarningDisplayOff();

#if wxUSE_DISPLAY
    //multi screen support
    wxDisplay display((unsigned int)0); //Get the settings for screen 0
    wxRect displayRect = display.GetGeometry();
#else
    wxSize scr = wxGetDisplaySize();
#endif

    wxFileSystem::AddHandler(new wxZipFSHandler);
    // Use a double-buffered visual if available, as it will give much smoother
    // animation.
    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks)
    int wx_gl_attribs[] = { 
			WX_GL_RGBA,
			WX_GL_DOUBLEBUFFER,
			0 };
    if (!InitGLVisual(wx_gl_attribs)) {
	int wx_gl_attribs_no_db[] = { WX_GL_RGBA, 0 };
	if (!InitGLVisual(wx_gl_attribs_no_db)) {
	    wxString m;
	    m.Printf(_T("This version of loch requires OpenGL to work, but it isn't available"));
	    wxMessageBox(m,_T("Loch") , wxOK | wxCENTRE | wxICON_EXCLAMATION);
	    exit(1);
	}
    }

#if wxUSE_DISPLAY
    this->frame = new lxFrame(this, _T("Loch"),
      wxPoint(displayRect.width / 8, displayRect.height / 8), 
      wxSize(3 * displayRect.width / 4, 3 * displayRect.height / 4));
#else
    this->frame = new lxFrame(this, _T("Loch"), wxPoint(scr.x / 8, scr.y / 8), 
      wxSize(3 * scr.x / 4, 3 * scr.y / 4));
#endif
  
    this->frame->Show(true);
#ifdef LOCH_VTK_BRIDGE
    if (vtkTrace != nullptr && std::strcmp(vtkTrace, "1") == 0)
      std::fprintf(stderr, "LOCH_VTK window shown\n");
#endif
    this->frame->canvas->SetFocus();

    if (this->argc > 1) {
      this->frame->m_fileToOpen = wxString(this->argv[1]);
    }

    return true;
}


void lxFrame::OpenFile(const wxString & fName)
{
      wxFileName tmpFN(fName);
      this->m_fileName = tmpFN.GetFullPath();
      this->m_fileDir  = tmpFN.GetPath();
      this->m_fileType = 0;
      this->DetectFileType();
      this->ReloadData();
      this->setup->ResetCamera();
      if (const char * rotate = std::getenv("LOCH_BASELINE_AUTOROTATE");
          rotate != nullptr && std::strcmp(rotate, "1") == 0) {
        this->canvas->StartBaselineRotation();
      }
      this->canvas->ForceRefresh();
      if (const char * exportName = std::getenv("LOCH_BASELINE_EXPORT")) {
        const wxString output = wxString::FromUTF8(exportName);
        this->CallAfter([this, output]() {
          lxRenderData & render = *this->m_renderData;
          render.m_askFName = false;
          render.m_imgFileName = output;
          const wxString extension = wxFileName(output).GetExt().Lower();
          render.m_imgFileType = extension == "pdf" ? 0 : extension == "png" ? 1 : 2;
          render.m_imgResolution = 150.0;
          render.m_imgWidth = 300.0;
          render.m_imgHeight = 200.0;
          render.m_scale = 2000.0;
          if (const char * white = std::getenv("LOCH_BASELINE_EXPORT_WHITE_BG"))
            render.m_imgWhiteBg = std::strcmp(white, "0") != 0;
          render.m_scaleMode = LXRENDER_FIT_SCREEN;
          if (const char * mode = std::getenv("LOCH_BASELINE_EXPORT_MODE")) {
            if (std::strcmp(mode, "width") == 0) render.m_scaleMode = LXRENDER_FIT_WIDTH;
            if (std::strcmp(mode, "height") == 0) render.m_scaleMode = LXRENDER_FIT_HEIGHT;
            if (std::strcmp(mode, "scale") == 0) render.m_scaleMode = LXRENDER_FIT_SCALE;
          }
          this->canvas->Refresh(false);
          this->canvas->Update();
          this->canvas->ctx.SetCurrent(*this->canvas);
          int repeats = 1;
          if (const char * repeatValue = std::getenv("LOCH_BASELINE_EXPORT_REPEAT"))
            repeats = std::max(1, std::min(10, std::atoi(repeatValue)));
          for (int iteration = 0; iteration < repeats; iteration++) {
            const auto exportStart = std::chrono::steady_clock::now();
            render.Render(this, this->canvas);
            const double exportMs = std::chrono::duration<double, std::milli>(
              std::chrono::steady_clock::now() - exportStart).count();
            fprintf(stderr, "LOCH_BASELINE export_ms=%.3f mode=%ld repeat=%d output=%s\n",
                    exportMs, render.m_scaleMode, iteration + 1, output.mb_str().data());
#ifdef LXLINUX
            fprintf(stderr, "LOCH_BASELINE rss_kib=%ld after=export repeat=%d\n",
                    baselineResidentKiB(), iteration + 1);
#endif
          }
        });
      }
      if (const char * sceneName = std::getenv("LOCH_BASELINE_SCENE_XML")) {
        const wxString scenePath = wxString::FromUTF8(sceneName);
        this->CallAfter([this, scenePath]() {
          wxXmlDocument document;
          wxXmlNode * scene = new wxXmlNode(wxXML_ELEMENT_NODE, _T("Scene"));
          this->setup->SaveToXMLNode(scene);
          this->setup->SaveSceneToXMLNode(scene);
          document.SetRoot(scene);
          fprintf(stderr, "LOCH_BASELINE scene_saved=%d output=%s\n",
                  document.Save(scenePath) ? 1 : 0, scenePath.mb_str().data());
        });
      }
      if (const char * presentationName = std::getenv("LOCH_BASELINE_PRESENTATION")) {
        const wxString presentationPath = wxString::FromUTF8(presentationName);
        this->CallAfter([this, presentationPath]() {
          wxXmlNode saved(wxXML_ELEMENT_NODE, _T("Scene"));
          this->setup->SaveToXMLNode(&saved);
          this->setup->SaveSceneToXMLNode(&saved);

          wxXmlNode * root = new wxXmlNode(wxXML_ELEMENT_NODE, _T("LochPresentation"));
          root->AddAttribute(_T("loop-animation"), _T("false"));
          root->AddAttribute(_T("scene-changes"), _T("true"));
          root->AddAttribute(_T("transparency-sorting"), _T("true"));
          auto appendScene = [this, root](const wxString & label) {
            wxXmlNode * scene = new wxXmlNode(wxXML_ELEMENT_NODE, _T("Scene"));
            this->setup->SaveToXMLNode(scene);
            this->setup->SaveSceneToXMLNode(scene);
            scene->AddAttribute(_T("name"), label);
            scene->AddAttribute(_T("duration"), _T("0.1"));
            scene->AddAttribute(_T("rotations"), _T("0"));
            scene->AddAttribute(_T("rotation-duration"), _T("15"));
            scene->AddAttribute(_T("walker-mode"), _T("false"));
            scene->AddAttribute(_T("transition-view"), _T("false"));
            root->AddChild(scene);
          };
          appendScene(_T("Opaque terrain"));
          this->setup->cam_dir += 30.0;
          if (this->setup->cam_dir >= 360.0) this->setup->cam_dir -= 360.0;
          this->setup->m_vis_surface = false;
          this->setup->UpdatePos();
          appendScene(_T("Terrain hidden"));
          this->setup->LoadFromXMLNode(&saved);
          this->setup->LoadSceneFromXMLNode(&saved);

          this->m_pres->SetRoot(root);
          this->m_presentationDlg->UpdateList();
          const bool savedPresentation = this->m_pres->Save(presentationPath);
          fprintf(stderr, "LOCH_BASELINE presentation_saved=%d scenes=2 output=%s\n",
                  savedPresentation ? 1 : 0, presentationPath.mb_str().data());
          if (savedPresentation && std::getenv("LOCH_BASELINE_PRESENTATION_EXPORT")) {
            this->canvas->ctx.SetCurrent(*this->canvas);
            this->m_presentationDlg->ExportPresentation();
            if (const char * afterName = std::getenv("LOCH_BASELINE_SCENE_AFTER")) {
              const wxString afterPath = wxString::FromUTF8(afterName);
              wxXmlDocument after;
              wxXmlNode * scene = new wxXmlNode(wxXML_ELEMENT_NODE, _T("Scene"));
              this->setup->SaveToXMLNode(scene);
              this->setup->SaveSceneToXMLNode(scene);
              after.SetRoot(scene);
              fprintf(stderr, "LOCH_BASELINE scene_after_saved=%d output=%s\n",
                      after.Save(afterPath) ? 1 : 0, afterPath.mb_str().data());
            }
          }
        });
      }
      if (const char * reloadValue = std::getenv("LOCH_BASELINE_RELOADS")) {
        const int reloads = std::max(0, std::min(10, std::atoi(reloadValue)));
        this->CallAfter([this, reloads]() {
          for (int iteration = 0; iteration < reloads; iteration++) {
            const auto reloadStart = std::chrono::steady_clock::now();
            this->ReloadData();
            this->setup->ResetCamera();
            const double reloadMs = std::chrono::duration<double, std::milli>(
              std::chrono::steady_clock::now() - reloadStart).count();
            fprintf(stderr, "LOCH_BASELINE reload_ms=%.3f repeat=%d\n", reloadMs, iteration + 1);
#ifdef LXLINUX
            fprintf(stderr, "LOCH_BASELINE rss_kib=%ld after=reload repeat=%d\n",
                    baselineResidentKiB(), iteration + 1);
#endif
          }
          this->canvas->ForceRefresh();
          if (const char * afterName = std::getenv("LOCH_BASELINE_EXPORT_AFTER_RELOAD")) {
            const wxString afterPath = wxString::FromUTF8(afterName);
            lxRenderData & render = *this->m_renderData;
            render.m_askFName = false;
            render.m_imgFileType = 1;
            render.m_imgFileName = afterPath;
            render.m_scaleMode = LXRENDER_FIT_SCREEN;
            this->canvas->Update();
            this->canvas->ctx.SetCurrent(*this->canvas);
            render.Render(this, this->canvas);
            fprintf(stderr, "LOCH_BASELINE reload_export=%s\n", afterPath.mb_str().data());
          }
        });
      }
}


#ifdef LXMACOSX
void lxApp::MacOpenFile(const wxString &fileName)
{
    this->frame->OpenFile(fileName);
}
#endif    
