
// EcsDoc.cpp : CEcsDoc 클래스의 구현
//

#include "stdafx.h"
#include <propkey.h>
// SHARED_HANDLERS는 미리 보기, 축소판 그림 및 검색 필터 처리기를 구현하는 ATL 프로젝트에서 정의할 수 있으며
// 해당 프로젝트와 문서 코드를 공유하도록 해 줍니다.
#ifndef SHARED_HANDLERS
#include "Ecs.h"
#endif

#include "MainFrm.h"
#include "EcsDoc.h"
#include "WarningDlg.h"
#include "EcsView.h"
#include "EcsDefine.h"

#include "SystemLoginDlg.h"
#include "SystemConfigDlg.h"
#include "UserCreateUserDlg.h"
#include "SystemScTimeDlg.h"
#include "UserGroupDlg.h"
#include "UserCreateGroupDlg.h"
#include "ViewJobListDlg.h"
#include "RecordSetWrap.h"
#include "SemiTestDlg.h"	// [LGLS 2026-08-13] 반자동 TEST
#include "EqpSuspendDlg.h"
#include "ViewUsageRackDlg.h"
#include "LogIoSkinDlg.h"
#include "LogEqpSkinDlg.h"
#include "LogMesSkinDlg.h"
#include "LogClientSkinDlg.h"
#include "LogEqpErrHisSkinDlg.h"
#include "LogEqpJobHisSkinDlg.h"
#include "LogWcsLogPgr.h"
#include "UserUserDlg.h"
#include "FireMessageDlg.h"
#include "ConfigStatus.h"
#include "DciRvCtrl.h"		// [LGLS 2026-09-09] 범례 rv 견본 색
#include "DciTrackCtrl.h"	// [LGLS 2026-09-09] 범례 트랙 견본 아이템 색
#include "DciStaticCtrl.h"	// [LGLS 2026-09-17] 작업대 명칭 두 색 글자
#include "ConfigLogDelete.h"



#include "EQP_ECD_MST.h"


#define DEF_LOGIN_SKIP

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

CCriticalSectionEx CEcsDoc::m_csLockSyncThread = CCriticalSectionEx();

int g_nTabCount;

int g_nPlcCount;


// CEcsDoc
//
IMPLEMENT_DYNCREATE(CEcsDoc, CDocument)

BEGIN_MESSAGE_MAP(CEcsDoc, CDocument)
	//신규추가
	//ON_COMMAND(ID_VIEW_RACK, &CEcsDoc::OnMenuClick_VIEW_RACK)
// 	ON_COMMAND(ID_USER_USER, &CEcsDoc::OnMenuClick_USER_USER)
// 	ON_COMMAND(ID_USER_CREATEUSER, &CEcsDoc::OnMenuClick_USER_CREATEUSER)
// 	ON_COMMAND(ID_USER_GROUP, &CEcsDoc::OnMenuClick_USER_GROUP)
// 	ON_COMMAND(ID_USER_CREATEGROUP, &CEcsDoc::OnMenuClick_USER_CREATEGROUP)
	//--신규추가
	
	
	//ON_COMMAND_RANGE(ID_SYSTEM_CONFIG, ID_SYSTEM_EQP_SUSPEND, &CEcsDoc::OnCommandRangeMainFrameCONFIGURATION)
	ON_COMMAND_RANGE(ID_SYSTEM_CONFIG, IDD_CONFIG_LOG_DELETE, &CEcsDoc::OnCommandRangeMainFrameCONFIGURATION)
	ON_COMMAND_RANGE(ID_SYSTEM_CONFIG, IDD_CONFIG_STATUS, &CEcsDoc::OnCommandRangeMainFrameCONFIGURATION)
	ON_COMMAND_RANGE(ID_VIEW_JOBLIST, ID_VIEW_SEARCH, &CEcsDoc::OnCommandRangeMainFrameVIEW)
	ON_COMMAND_RANGE(ID_MONITORING_1F, ID_MONITORING_ASSEMBLE, &CEcsDoc::OnCommandRangeMainFrameMONITORING)
	ON_COMMAND_RANGE(ID_LANGUAGE_KOR, ID_LANGUAGE_HUNGARIAN, &CEcsDoc::OnCommandRangeMainFrameNATION)
	// [LGLS 2026-09-12] ★MANUAL 탭 [크레인] 이 비활성이던 원인★ 09-10 에 범위 끝을 RTV(35047) 로 줄이면서
	//   ID_MANUAL_SC(35048) 가 범위 밖으로 나가 MFC 가 처리기 없는 명령으로 보고 자동 비활성화했다.
	//   ID 순서가 JOB(35046) < RTV(35047) < SC(35048) 이므로 끝을 SC 로 (공PLT IDD_MANUAL_EMPTY=35049 는 여전히 제외).
	ON_COMMAND_RANGE(ID_MANUAL_JOB, ID_MANUAL_SC, &CEcsDoc::OnCommandRangeMainFrameMANUAL)
	ON_COMMAND_RANGE(ID_LOG_IO, IDD_LOG_WCS_LOG_PGR, &CEcsDoc::OnCommandRangeMainFrameLOG)
	//ON_COMMAND_RANGE(ID_LOG_IO, ID_LOG_CLIENT, &CEcsDoc::OnCommandRangeMainFrameLOG)
	ON_COMMAND_RANGE(ID_USER_USER, ID_USER_GROUP, &CEcsDoc::OnCommandRangeMainFrameUSER)
	ON_COMMAND_RANGE(ID_STATUS_CV, ID_STATUS_WC1, &CEcsDoc::OnCommandRangeMainFrameSTATUS)
	ON_COMMAND_RANGE(ID_MONITORING_VIEW_JOBNO, ID_MONITORING_VIEW_PRODINFO, &CEcsDoc::OnCommandTrackTextMode)
	ON_UPDATE_COMMAND_UI_RANGE(ID_MONITORING_VIEW_JOBNO, ID_MONITORING_VIEW_PRODINFO, &CEcsDoc::OnUpdateTrackTextMode)	// [LGLS 2026-08-22] 선택 상태 표시	// [LGLS 2026-07-20 재적용]
	ON_COMMAND(ID_ALARM_SHOW, &CEcsDoc::OnCommandAlarmShow)	// [LGLS 2026-08-22]
	ON_COMMAND(ID_MANUAL_SEMITEST, &CEcsDoc::OnCommandSemiTestOpen)	// [LGLS 2026-08-13]
	ON_COMMAND(ID_MANUAL_TESTCLEAR, &CEcsDoc::OnCommandSemiTestClear)	// [LGLS 2026-08-13]
	ON_COMMAND(ID_MANUAL_CVCLEAR, &CEcsDoc::OnCommandCvClear)	// [LGLS 2026-11-04] CV 지우기
END_MESSAGE_MAP()


// CEcsDoc 생성/소멸
//
CString g_strEcsPath;

// [LGLS 2026-09-09] 실행 파일(Ecs.exe)이 있는 폴더. 끝에 역슬래시는 붙이지 않는다
//   (ECS_INI_FILE 등이 "\\Ecs.ini" 를 덧붙인다).
static CString GetExeFolder()
{
	TCHAR szExe[MAX_PATH] = {0};
	::GetModuleFileName(NULL, szExe, MAX_PATH);
	CString strPath(szExe);
	int nPos = strPath.ReverseFind(_T('\\'));
	if (nPos > 0) strPath = strPath.Left(nPos);
	return strPath;
}

CEcsDoc::CEcsDoc()
{
	// [LGLS 2026-09-29] 출발지/도착지 이름표 캐시 - 미초기화로 엉뚱한 값이 되지 않게 (사용자 지시)
	m_dwPosDefTick = 0;
	m_bViewFirstLoad = FALSE;
	m_nTrackTextMode = 1;	// [LGLS 2026-08-22] 기본=작업번호(ApplyTrackTextMode 규약: 1=작업번호 0=트랙번호 2=제품정보)
	m_dwAliveJobTick = 0;
	m_dwJobCacheVer = 0;
	m_hWndViewRackDlg = NULL;
	m_bExit = false;

	// [LGLS 2026-09-09] 현재 디렉터리가 아니라 실행 파일 폴더를 쓴다.
	//   현재 디렉터리는 파일 대화상자 한 번에 바뀌고, 바로가기로 띄우면 처음부터 다르다.
	//   그 탓에 Ecs.ini 를 엉뚱한 폴더에서 읽어 [MENU] 설정이 안 먹는 일이 있었다.
	g_strEcsPath = GetExeFolder();
	m_pCollectDB = NULL;
	m_pCollectRequest = NULL;
	m_CollectCellInfo.m_bRequest = FALSE;
	m_CollectCellInfo.m_strAGING_TYP = _T("0");
	m_CollectCellInfo.m_strBANK = _T("0");
	m_CollectCellInfo.m_strWH_TYP = _T("0");
	m_CollectJOB_MST.m_bRequest = FALSE;
	m_CollectJOB_MST.m_strWH_TYP = _T("10");
	m_pJob = new CJobCollection(this);


	//cconfig 생성
	m_pConfig = new CConfig(this);
	DEBUGER_ASSERT_VALID(m_pConfig != NULL);

	m_WH_TYP = m_pConfig->m_strWH_WH_TYP;
	m_CollectJOB_MST.m_strWH_TYP = m_WH_TYP;
	m_enSelectedLayout = (EN_LAYOUT)m_pConfig->m_nUSER_LAST_TAB_INDEX;
	if(m_enSelectedLayout < 0 || m_enSelectedLayout > EN_CHIN_LAST)
	{
		m_enSelectedLayout = EN_LFC_G;
	}
	m_pLang = NULL;
	m_strId = _T("");
	m_enLang = (EN_LANG)m_pConfig->m_nUSER_LAST_LANG;

	m_pUrmDBAccess = NULL;
	m_pDlgUrmDBAccess = NULL;

	m_pLoginDlg = NULL;
	m_pViewJobListDlg = NULL;
	m_pViewUsageRackDlg = NULL;
	m_pEqpSuspendDlg = NULL;

	m_pManualRtv = NULL;
	m_pManualSc = NULL;
	m_pScManualRet = NULL;
	m_pManualJob = NULL;
	m_pManualLogin = NULL;
	m_pSemiTest = NULL;	// [LGLS 2026-08-13]

	m_pConfigStatus = NULL;

	m_pCvSkinDlg = NULL;
	m_pWarningDlg = NULL;
	m_pScSkinDlg = NULL;
	m_pRtvSkinDlg = NULL;

	m_pLogIoSkinDlg = NULL;
	m_pLogEqpSkinDlg = NULL;
	m_pLogClientSkinDlg = NULL;
	m_pConfigLogDelete = NULL;
	m_pLogMesSkinDlg = NULL;
	m_pLogWcsSkinDlg = NULL;
	m_pLogEqpErrHis=NULL;
	m_pLogJobHis=NULL;

	m_pErrorMst = NULL;
	m_pFireMessageDlg = NULL;
	m_pViewSearchDlg = NULL;
	
	m_pUserUserDlg = NULL;

	m_blConnectStatus = FALSE;
	m_blJobList = FALSE;
	m_blJobListDb = FALSE;
	//m_nFireCollect = TRUE;
	m_blManualLogin = FALSE;
	
	m_bDebugMode = FALSE;
	m_bDebugStart = FALSE;
	m_strBypassChkYn = _T("N");

	m_bMoveFlag = FALSE; //1


	//DB LANG 설정
	ConfigDbLang();
}

//DB에 따라서 변수 설정
void CEcsDoc::ConfigDbLang()
{
#if ORACLE
	SYSDATE = _T("SYSDATE");
	NVL = _T("NVL");
#elif  POSTGRESQL
	SYSDATE = _T("NOW()");
	NVL = _T("COALESCE");
#elif MSSQL
	SYSDATE = _T("GETDATE()");	// [LGLS]
	NVL = _T("COALESCE");
#endif
}

CString CEcsDoc::TO_NUMBER(CString pVALUE)
{
	CString RtnValue;

#if ORACLE
	RtnValue = _T("TO_NUMBER(") + pVALUE + _T(")");
#elif POSTGRESQL
	RtnValue = pVALUE + _T("::integer");
#elif MSSQL
	RtnValue = _T("CAST(") + pVALUE + _T(" AS INT)");	// [LGLS]
#endif

	return RtnValue;
}

CEcsDoc::~CEcsDoc()
{
	if(m_pCollectDB != NULL){ delete m_pCollectDB;}
	if(m_pCollectRequest != NULL){ delete m_pCollectRequest;}
	if(m_pLang != NULL){ delete m_pLang;}
	if(m_pUrmDBAccess != NULL){ delete m_pUrmDBAccess;}
	if(m_pDlgUrmDBAccess != NULL){ delete m_pDlgUrmDBAccess;}
	if(m_pViewJobListDlg != NULL){ delete m_pViewJobListDlg;}
	if(m_pCvSkinDlg != NULL){ delete m_pCvSkinDlg;}
	if(m_pScSkinDlg != NULL){ delete m_pScSkinDlg;}
	if(m_pRtvSkinDlg != NULL){ delete m_pRtvSkinDlg;}
	if(m_pViewUsageRackDlg != NULL) { delete m_pViewUsageRackDlg;}
	// [LGLS 2026-09-10] 반자동 창들은 PostNcDestroy 에서 스스로 지운다.
	//   여기서 delete 하면 소멸자 -> DestroyWindow -> PostNcDestroy -> delete this 로
	//   두 번 지운다. 창이 살아 있으면 파괴만 요청하고 지우는 일은 창에 맡긴다
	//   (이미 닫힌 창이면 포인터는 벌써 NULL 이다).
	if(m_pManualRtv != NULL && ::IsWindow(m_pManualRtv->m_hWnd)) m_pManualRtv->DestroyWindow();
	m_pManualRtv = NULL;
	if(m_pManualSc != NULL && ::IsWindow(m_pManualSc->m_hWnd)) m_pManualSc->DestroyWindow();
	m_pManualSc = NULL;
	if(m_pManualJob != NULL && ::IsWindow(m_pManualJob->m_hWnd)) m_pManualJob->DestroyWindow();
	m_pManualJob = NULL;
	if(m_pScManualRet != NULL) { delete m_pScManualRet;} 
	if(m_pSemiTest != NULL){ if(::IsWindow(m_pSemiTest->m_hWnd)) m_pSemiTest->DestroyWindow(); delete m_pSemiTest; m_pSemiTest = NULL; }	// [LGLS 2026-08-13]
	if(m_pConfigStatus != NULL) { delete m_pConfigStatus;}
	if(m_pManualLogin != NULL) { delete m_pManualLogin;}
	if(m_pLogIoSkinDlg != NULL) { delete m_pLogIoSkinDlg;}
	if(m_pLogEqpSkinDlg != NULL) { delete m_pLogEqpSkinDlg;}
	if(m_pLogClientSkinDlg != NULL) { delete m_pLogClientSkinDlg;}
	if(m_pConfigLogDelete != NULL) { delete m_pConfigLogDelete;} 
	if(m_pLogMesSkinDlg != NULL) { delete m_pLogMesSkinDlg;}
	if(m_pLogWcsSkinDlg != NULL) { delete m_pLogWcsSkinDlg;}
	if(m_pErrorMst != NULL) {delete m_pErrorMst;};
	if(m_pLogEqpErrHis != NULL) {delete m_pLogEqpErrHis;};
	if(m_pLogJobHis != NULL) {delete m_pLogJobHis;};
	if(m_pFireMessageDlg != NULL) {delete m_pFireMessageDlg;};
	if(m_pViewSearchDlg != NULL) {delete m_pViewSearchDlg;};
	if(m_pUserUserDlg != NULL) {delete m_pUserUserDlg;};
	if(m_pEqpSuspendDlg != NULL) {delete m_pEqpSuspendDlg;};
	if(m_pConfig != NULL) {delete m_pConfig;};
	if(m_pJob != NULL) {delete m_pJob;};
	if(m_pLoginDlg != NULL) {delete m_pLoginDlg;};

	CTrackInfo* pTrack = NULL;
	for (int i= 0; i<m_pTrackInfos.GetSize(); ++i)
	{
		//@@@@
		pTrack = m_pTrackInfos[i];
		if(pTrack != NULL && pTrack->m_pCV_DATA != NULL)
		{
			delete pTrack->m_pCV_DATA;
		}
		if(pTrack != NULL)
		{
			delete pTrack;
			pTrack = NULL;
		}
	}
	m_pTrackInfos.RemoveAll();

	int i =0; 
	int nEqiupCnt = m_pEquipments.GetSize();
	for(i = 0; i<m_pEquipments.GetSize(); ++i)
		delete m_pEquipments[i];

	for (i = 0; i<m_pEcsLayOuts.GetSize(); ++i)
		delete m_pEcsLayOuts[i];
	m_pEcsLayOuts.RemoveAll();
	
	//SK:) 죽
	m_pEquipments.RemoveAll();

}

void CEcsDoc::OnCommandRangeMainFrameUSER(UINT nID)
{
	switch(nID)
	{
	case ID_USER_USER:
		{
			if (!Permission(_T("CUserUserDlg"), SEL_YN))
			{
				AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
				return;
			}

			if (m_pUserUserDlg == NULL)
			{
				m_pUserUserDlg = new CUserUserDlg(this);
				this->m_pUserUserDlg->Create(IDD_USER_USER);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pUserUserDlg->GetWindowRect(&Rect); 

				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pUserUserDlg->SetWindowPos(&m_pUserUserDlg->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);

			}
			::SetWindowPos(m_pUserUserDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pUserUserDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pUserUserDlg->m_hWnd, SW_SHOWNORMAL);

			break;
		}
	}
}

// [LGLS 2026-08-22] 리본 [알람] 버튼 - 작업 체류 경고창을 강제로 띄운다.
//   창은 CEcsView::OnInitialUpdate 에서 미리 만들어 숨겨 두므로 여기서는 표시만 한다.
void CEcsDoc::OnCommandAlarmShow()
{
	if (m_pWarningDlg == NULL || !::IsWindow(m_pWarningDlg->GetSafeHwnd()))
	{
		AfxMessageBox(GetMsgLangDef(_T("알람 창이 준비되지 않았습니다")));
		return;
	}
	// [LGLS 2026-08-23] STOP 으로 꺼 둔 자동 표시를 여기서 다시 켠다.
	((CWarningDlg*)m_pWarningDlg)->m_bMute = FALSE;
	m_pWarningDlg->ShowWindow(SW_SHOW);
	m_pWarningDlg->SetForegroundWindow();
}

void CEcsDoc::OnCommandRangeMainFrameLOG(UINT nID)
{
	switch(nID)
	{
		case ID_LOG_IO:
			{
				if (!Permission(_T("CLogIoSkinDlg"), SEL_YN))
				{
					AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
					return;
				}

				if (m_pLogIoSkinDlg == NULL)
				{
					m_pLogIoSkinDlg = new CLogIoSkinDlg(this);
					this->m_pLogIoSkinDlg->Create(IDD_LOG_IO);
					CRect MainRect;
					CRect Rect;
					CRect PosRect;
					::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
					this->m_pLogIoSkinDlg->GetWindowRect(&Rect); 

					PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
					PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
					this->m_pLogIoSkinDlg->SetWindowPos(&m_pLogIoSkinDlg->wndTop, PosRect.left, PosRect.top, 
						Rect.Width(), Rect.Height(), 
						SWP_SHOWWINDOW);

				}
				::SetWindowPos(m_pLogIoSkinDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				::SetWindowPos(m_pLogIoSkinDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				ShowWindow(m_pLogIoSkinDlg->m_hWnd, SW_SHOWNORMAL);
				break;
			}
		case ID_LOG_EQP_HIS:
			{
				if (!Permission(_T("CLogEqpErrHisSkinDlg"), SEL_YN))
				{
					AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
					return;
				}

				if (m_pLogEqpSkinDlg == NULL)
				{
					m_pLogEqpSkinDlg = new CLogEqpErrHisSkinDlg(this);
					this->m_pLogEqpSkinDlg->Create(IDD_LOG_EQP_ERR_HIS);
					CRect MainRect;
					CRect Rect;
					CRect PosRect;
					::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
					this->m_pLogEqpSkinDlg->GetWindowRect(&Rect); 

					PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
					PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
					this->m_pLogEqpSkinDlg->SetWindowPos(&m_pLogEqpSkinDlg->wndTop, PosRect.left, PosRect.top, 
						Rect.Width(), Rect.Height(), 
						SWP_SHOWWINDOW);

				}
				::SetWindowPos(m_pLogEqpSkinDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				::SetWindowPos(m_pLogEqpSkinDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				ShowWindow(m_pLogEqpSkinDlg->m_hWnd, SW_SHOWNORMAL);
				break;
			}
		case ID_LOG_CLIENT:
			{
				if (!Permission(_T("CLogClientSkinDlg"), SEL_YN))
				{
					AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
					return;
				}

				if (m_pLogClientSkinDlg == NULL)
				{
					m_pLogClientSkinDlg = new CLogClientSkinDlg(this);
					this->m_pLogClientSkinDlg->Create(IDD_LOG_CLIENT);
					CRect MainRect;
					CRect Rect;
					CRect PosRect;
					::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
					this->m_pLogClientSkinDlg->GetWindowRect(&Rect); 

					PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
					PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
					this->m_pLogClientSkinDlg->SetWindowPos(&m_pLogClientSkinDlg->wndTop, PosRect.left, PosRect.top, 
						Rect.Width(), Rect.Height(), 
						SWP_SHOWWINDOW);

				}
				::SetWindowPos(m_pLogClientSkinDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				::SetWindowPos(m_pLogClientSkinDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				ShowWindow(m_pLogClientSkinDlg->m_hWnd, SW_SHOWNORMAL);
				break;
			}
		case ID_LOG_MES:
			{
				if (!Permission(_T("CLogMesSkinDlg"), SEL_YN))
				{
					AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
					return;
				}

				if (m_pLogMesSkinDlg == NULL)
				{
					m_pLogMesSkinDlg = new CLogMesSkinDlg(this);
					this->m_pLogMesSkinDlg->Create(IDD_LOG_MES);
					CRect MainRect;
					CRect Rect;
					CRect PosRect;
					::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
					this->m_pLogMesSkinDlg->GetWindowRect(&Rect); 

					PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
					PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
					this->m_pLogMesSkinDlg->SetWindowPos(&m_pLogMesSkinDlg->wndTop, PosRect.left, PosRect.top, 
						Rect.Width(), Rect.Height(), 
						SWP_SHOWWINDOW);

				}
				::SetWindowPos(m_pLogMesSkinDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				::SetWindowPos(m_pLogMesSkinDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				ShowWindow(m_pLogMesSkinDlg->m_hWnd, SW_SHOWNORMAL);
				break;
			}
		case ID_LOG_JOB_HIS:
			{
				if (!Permission(_T("CLogEqpJobHisSkinDlg"), SEL_YN))
				{
					AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
					return;
				}

				if (m_pLogJobHis == NULL)
				{
					m_pLogJobHis = new CLogEqpJobHisSkinDlg(this);
					this->m_pLogJobHis->Create(IDD_LOG_EQP_JOB_HIS);
					CRect MainRect;
					CRect Rect;
					CRect PosRect;
					::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
					this->m_pLogJobHis->GetWindowRect(&Rect); 

					PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
					PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
					this->m_pLogJobHis->SetWindowPos(&m_pLogJobHis->wndTop, PosRect.left, PosRect.top, 
						Rect.Width(), Rect.Height(), 
						SWP_SHOWWINDOW);

				}
				::SetWindowPos(m_pLogJobHis->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				::SetWindowPos(m_pLogJobHis->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				ShowWindow(m_pLogJobHis->m_hWnd, SW_SHOWNORMAL);
				break;
			}
			case IDD_LOG_WCS_LOG_PGR:
			{

				if (m_pLogWcsSkinDlg == NULL)
				{
					m_pLogWcsSkinDlg = new CLogWcsLogPgr(this);
					this->m_pLogWcsSkinDlg->Create(IDD_LOG_WCS_LOG_PGR);
					CRect MainRect;
					CRect Rect;
					CRect PosRect;
					::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
					this->m_pLogWcsSkinDlg->GetWindowRect(&Rect); 

					PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
					PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
					this->m_pLogWcsSkinDlg->SetWindowPos(&m_pLogWcsSkinDlg->wndTop, PosRect.left, PosRect.top, 
						Rect.Width(), Rect.Height(), 
						SWP_SHOWWINDOW);

				}
				::SetWindowPos(m_pLogWcsSkinDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				::SetWindowPos(m_pLogWcsSkinDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
				ShowWindow(m_pLogWcsSkinDlg->m_hWnd, SW_SHOWNORMAL);
				break;
			}
	}
}
	

void CEcsDoc::OnCommandRangeMainFrameMANUAL(UINT nID)
{
	switch(nID)
	{
	case ID_MANUAL_JOB:
		{
			//if (!Permission(_T("CManualJob"), INS_YN))
			//{
			//	AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
			//	return;
			//}

			if(m_pManualJob == NULL)
			{
				// [LGLS 재적용] 반자동 작업 비밀번호(ManualLogin) 제거 - 바로 ManualJob 오픈
				m_blManualLogin = TRUE;
				m_pManualJob = new CManualJob(this, m_pDlgUrmDBAccess);
				this->m_pManualJob->Create(IDD_MANAUL_JOB);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);
				this->m_pManualJob->GetWindowRect(&Rect);
				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2;
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2;
				this->m_pManualJob->SetWindowPos(&m_pManualJob->wndTop, PosRect.left, PosRect.top,
					Rect.Width(), Rect.Height(),
					SWP_SHOWWINDOW);
			}
			::SetWindowPos(m_pManualJob->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pManualJob->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pManualJob->m_hWnd, SW_SHOWNORMAL);

			/*if (m_pManualJob == NULL)
			{
				m_pManualJob = new CManualJob(this, m_pDlgUrmDBAccess);
				this->m_pManualJob->Create(IDD_MANAUL_JOB);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pManualJob->GetWindowRect(&Rect); 

				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pManualJob->SetWindowPos(&m_pManualJob->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);

			}
			::SetWindowPos(m_pManualJob->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pManualJob->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pManualJob->m_hWnd, SW_SHOWNORMAL);*/
			break;
			

		}
	case ID_MANUAL_RTV:
		{
			if (false && !Permission(_T("CManualRtv"), INS_YN)) // [LGLS 재적용] 반자동 RTV 권한체크 해제(JOB/SC와 일관)
			{
				AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
				return;
			}

			if (m_pManualRtv == NULL)
			{
				m_pManualRtv = new CManualRtv(this, m_pDlgUrmDBAccess);
				this->m_pManualRtv->Create(IDD_MANAUL_RTV);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pManualRtv->GetWindowRect(&Rect); 

				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pManualRtv->SetWindowPos(&m_pManualRtv->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);

			}
			::SetWindowPos(m_pManualRtv->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pManualRtv->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pManualRtv->m_hWnd, SW_SHOWNORMAL);
			break;
		}
	case ID_MANUAL_SC:
		{
			//if (!Permission(_T("CManualSc"), INS_YN))
			//{
			//	AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
			//	return;
			//}

			if (m_pManualSc == NULL)
			{
				m_pManualSc = new CManualSc(this, m_pDlgUrmDBAccess);
				this->m_pManualSc->Create(IDD_MANAUL_SC);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pManualSc->GetWindowRect(&Rect); 

				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pManualSc->SetWindowPos(&m_pManualSc->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);

			}
			::SetWindowPos(m_pManualSc->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pManualSc->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pManualSc->m_hWnd, SW_SHOWNORMAL);
			break;
		}
	}
}




// [LGLS 2026-09-01] 작업정보 팝업 - 대화상자 모드 진입점 (종전 ID_VIEW_JOBLIST 처리부를 함수로 복원)
void CEcsDoc::OpenJobListDialog()
{

			if (!Permission(_T("CViewJobListDlg"), SEL_YN))
			{
				AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
				return;
			}

			if (m_pViewJobListDlg == NULL)
			{
				m_pViewJobListDlg = new CViewJobListDlg(this);
				this->m_pViewJobListDlg->Create(IDD_VIEW_JOBLIST1);
			
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pViewJobListDlg->GetWindowRect(&Rect); 

				double dWidth = Rect.Width() * m_pMaxSizeX;
				double dHeight = Rect.Height() * m_pMaxSizeX;


				//PosRect.left = ((MainRect.right  - MainRect.left) - dWidth)  / 2; 
				//PosRect.top  = ((MainRect.bottom - MainRect.top)  - dHeight) / 2; 

				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pViewJobListDlg->SetWindowPos(&m_pViewJobListDlg->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);
				
			}
			::SetWindowPos(m_pViewJobListDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pViewJobListDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pViewJobListDlg->m_hWnd, SW_SHOWNORMAL);
}

void CEcsDoc::OnCommandRangeMainFrameVIEW(UINT nID)
{
	switch(nID)
	{
	case ID_VIEW_JOBLIST:
		{
			// [LGLS 2026-09-19] 옛 도킹 판넬 폐지 - 늘 작업정보 대화상자를 연다.
			OpenJobListDialog();
			break;
		}
	case ID_VIEW_USAGE:
		{
			if (!Permission(_T("CViewUsageRackDlg"), SEL_YN))
			{
				AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
				return;
			}

			if (m_pViewUsageRackDlg == NULL)
			{
				m_pViewUsageRackDlg = new CViewUsageRackDlg(this);
				this->m_pViewUsageRackDlg->Create(IDD_VIEW_USAGE_RACK);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pViewUsageRackDlg->GetWindowRect(&Rect); 

				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pViewUsageRackDlg->SetWindowPos(&m_pViewUsageRackDlg->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);

			}
			::SetWindowPos(m_pViewUsageRackDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pViewUsageRackDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pViewUsageRackDlg->m_hWnd, SW_SHOWNORMAL);
			break;
		}
	case ID_VIEW_SEARCH:
		{
			if (!Permission(_T("CViewSearchDlg"), SEL_YN))
			{
				AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
				return;
			}

			if (m_pViewSearchDlg == NULL)
			{
				m_pViewSearchDlg = new CViewSearchDlg(this);
				this->m_pViewSearchDlg->Create(IDD_VIEW_SEARCH);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pViewSearchDlg->GetWindowRect(&Rect); 

				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pViewSearchDlg->SetWindowPos(&m_pViewSearchDlg->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);

			}
			::SetWindowPos(m_pViewSearchDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pViewSearchDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pViewSearchDlg->m_hWnd, SW_SHOWNORMAL);
			break;
		}
	}
}

void CEcsDoc::OnCommandRangeMainFrameSTATUS(UINT nID)
{
}

void CEcsDoc::OnCommandRangeMainFrameMONITORING(UINT nID)
{
	m_enSelectedLayout = (EN_LAYOUT)(nID - ID_MONITORING_NON);
	::PostMessage(m_hWndView, WM_USER_REFRESH_LAYOUT, (WPARAM)this, (LPARAM)m_enSelectedLayout);
	m_pConfig->m_nUSER_LAST_TAB_INDEX = m_enSelectedLayout;
	m_pConfig->SaveConfigMONITOR();
}

void CEcsDoc::OnCommandRangeMainFrameNATION(UINT nID)
{
	switch(nID)
	{
	case ID_LANGUAGE_KOR:
		{
			m_enLang = EN_KOR;
			break;
		}
	case ID_LANGUAGE_ENGLISH:
		{
			m_enLang = EN_ENG;
			break;
		}
	case ID_LANGUAGE_CHIN:
		{
			m_enLang = EN_CHIN;
			break;
		}
	case ID_LANGUAGE_HUNGARIAN:
		{
			m_enLang = EN_HUN;
			break;
		}    
	}
	//구현1
	//DLG 띄어잇는 곳에 REFRESH 메시지
	//
	SetMsgLangDef();
	UpdateRibbonLang();
	m_pConfig->m_nUSER_LAST_LANG = m_enLang;
	m_pConfig->SaveConfigLANG();
}

void CEcsDoc::OnCommandRangeMainFrameCONFIGURATION(UINT nID)
{
	switch(nID)
	{
	case ID_SYSTEM_CONFIG:
		{
			break;
		}
	case ID_SYSTEM_LOGIN:
		{
			m_pLoginDlg->InitializeUser();
			break;
		}
	case ID_SYSTEM_INVENTORY:
		{
			// [LGLS 2026-08-05 재적용] 재고정보(ViewRackDlg)는 삭제됨 - 신규 WCS 는 재고 관리 제외
			break;
		}
	case ID_SYSTEM_EQP_SUSPEND:
		{
			if (!Permission(_T("CEqpSuspend"), SEL_YN))
			{
				AfxMessageBox(GetMsgLangDef(_T("권한이 없습니다")));
				return;
			}

			if (m_pEqpSuspendDlg == NULL)
			{
				m_pEqpSuspendDlg = new CEqpSuspendDlg(this);
				this->m_pEqpSuspendDlg->Create(IDD_EQP_SUSPEND);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pEqpSuspendDlg->GetWindowRect(&Rect); 

				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pEqpSuspendDlg->SetWindowPos(&m_pEqpSuspendDlg->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);

			}
			::SetWindowPos(m_pEqpSuspendDlg->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pEqpSuspendDlg->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pEqpSuspendDlg->m_hWnd, SW_SHOWNORMAL);
			break;
		}    
	case IDD_CONFIG_LOG_DELETE:
		{

			if (m_pConfigLogDelete == NULL)
			{
				m_pConfigLogDelete = new CConfigLogDelete(this);
				this->m_pConfigLogDelete->Create(IDD_CONFIG_LOG_DELETE);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pConfigLogDelete->GetWindowRect(&Rect); 

				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pConfigLogDelete->SetWindowPos(&m_pConfigLogDelete->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);

			}
			::SetWindowPos(m_pConfigLogDelete->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pConfigLogDelete->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pConfigLogDelete->m_hWnd, SW_SHOWNORMAL);
			break;
		}    
	case IDD_CONFIG_STATUS:
		{
			if (m_pConfigStatus == NULL)
			{
				m_pConfigStatus = new CConfigStatus(this);
				this->m_pConfigStatus->Create(IDD_CONFIG_STATUS);
				CRect MainRect;
				CRect Rect;
				CRect PosRect;
				::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
				this->m_pConfigStatus->GetWindowRect(&Rect); 
			
				PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
				PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
				this->m_pConfigStatus->SetWindowPos(&m_pConfigStatus->wndTop, PosRect.left, PosRect.top, 
					Rect.Width(), Rect.Height(), 
					SWP_SHOWWINDOW);
			
			}
			::SetWindowPos(m_pConfigStatus->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			::SetWindowPos(m_pConfigStatus->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
			ShowWindow(m_pConfigStatus->m_hWnd, SW_SHOWNORMAL);
			break;
		}
	}
}

BOOL CEcsDoc::OnNewDocument()
{
	if (!CDocument::OnNewDocument())
		return FALSE;

	return Initialize();
}

BOOL CEcsDoc::CanCloseFrame(CFrameWnd* pFrame) 
{
	if (m_strId !=_T(""))
	{
		if (AfxMessageBox(GetMsgLangDef(_T("종료하시겠습니까?")), MB_OKCANCEL) == IDCANCEL)
			return FALSE;
	}
	for(int i=0; i< m_pEquipments.GetSize(); ++i)
	{
		::SetEvent(m_pEquipments[i]->m_hEventArray[CEquipment::enEventKill]);
	}


	m_bExit = true;
	Sleep(5000);
	
	return CDocument::CanCloseFrame(pFrame);
}

void CEcsDoc::Serialize(CArchive& ar)
{
	if (ar.IsStoring())	{	}
	else{	}
}

#ifdef SHARED_HANDLERS

// 축소판 그림을 지원합니다.
void CEcsDoc::OnDrawThumbnail(CDC& dc, LPRECT lprcBounds)
{
	// 문서의 데이터를 그리려면 이 코드를 수정하십시오.
	dc.FillSolidRect(lprcBounds, RGB(255, 255, 255));

	CString strText = _T("TODO: implement thumbnail drawing here");
	LOGFONT lf;

	CFont* pDefaultGUIFont = CFont::FromHandle((HFONT) GetStockObject(DEFAULT_GUI_FONT));
	pDefaultGUIFont->GetLogFont(&lf);
	lf.lfHeight = 36;

	CFont fontDraw;
	fontDraw.CreateFontIndirect(&lf);

	CFont* pOldFont = dc.SelectObject(&fontDraw);
	dc.DrawText(strText, lprcBounds, DT_CENTER | DT_WORDBREAK);
	dc.SelectObject(pOldFont);
}

// 검색 처리기를 지원합니다.
void CEcsDoc::InitializeSearchContent()
{
	CString strSearchContent;
	// 문서의 데이터에서 검색 콘텐츠를 설정합니다.
	// 콘텐츠 부분은 ";"로 구분되어야 합니다.

	// 예: strSearchContent = _T("point;rectangle;circle;ole object;");
	SetSearchContent(strSearchContent);
}

void CEcsDoc::SetSearchContent(const CString& value)
{
	if (value.IsEmpty())
	{
		RemoveChunk(PKEY_Search_Contents.fmtid, PKEY_Search_Contents.pid);
	}
	else
	{
		CMFCFilterChunkValueImpl *pChunk = NULL;
		ATLTRY(pChunk = new CMFCFilterChunkValueImpl);
		if (pChunk != NULL)
		{
			pChunk->SetTextValue(PKEY_Search_Contents, value, CHUNK_TEXT);
			SetChunkValue(pChunk);
		}
	}
}

#endif // SHARED_HANDLERS

// CEcsDoc 진단
//
#ifdef _DEBUG
void CEcsDoc::AssertValid() const
{
	CDocument::AssertValid();
}

void CEcsDoc::Dump(CDumpContext& dc) const
{
	CDocument::Dump(dc);
}
#endif //_DEBUG

BOOL CEcsDoc::InitializeDB() //생성자 초기화
{
	m_pUrmDBAccess = new CURMDBAccess(this, new CAdoDB(this));
	m_pDlgUrmDBAccess = new CURMDBAccess(this, new CAdoDB(this));
	if(IsConnectDB(m_pUrmDBAccess) == FALSE){ return FALSE; };
	if(IsConnectDB(m_pDlgUrmDBAccess) == FALSE){ return FALSE; };
	return TRUE;
}

BOOL CEcsDoc::IsConnectDB(CURMDBAccess* pDbAccess)
{
	if(pDbAccess == NULL){ return FALSE; };
	if(pDbAccess->m_pAdoDB == NULL){ return FALSE; };
	if(pDbAccess->m_pAdoDB->m_bConnected == FALSE)
	{
		// [LGLS 2026-09-10] 종전에는 한 번 확인에 ConnectDB 를 두 번 불렀다.
		//   접속이 안 되는 동안 실패 알림도 두 배로 났다. 한 번만 시도한다.
		BOOL bOk = pDbAccess->m_pAdoDB->ConnectDB();
		if (m_blJobListDb == FALSE)
			m_blJobListDb = bOk;
		return bOk;
	};
	return pDbAccess->m_pAdoDB->m_bConnected;
}


BOOL CEcsDoc::IsConnectDB()
{
	return IsConnectDB(m_pUrmDBAccess);
}

BOOL CEcsDoc::IsConnectDB_DLG()
{
	return IsConnectDB(m_pDlgUrmDBAccess);
}



// CEcsDoc 명령
//
BOOL CEcsDoc::Initialize()
{
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);

	// [LGLS 2026-09-10 임시] 종료 시 누수 목록을 파일로 받는다.
	//   기본은 디버거 출력이라 붙어 있지 않으면 볼 수 없다.
	{
		static HANDLE s_hLeak = INVALID_HANDLE_VALUE;
		if (s_hLeak == INVALID_HANDLE_VALUE)
		{
			CString strDir = g_strEcsPath + _T("\\LOG");
			::CreateDirectory(strDir, NULL);
			CString strPath = strDir + _T("\\ECS_LEAKDUMP.txt");
			s_hLeak = ::CreateFile(strPath, GENERIC_WRITE, FILE_SHARE_READ, NULL,
				CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
			if (s_hLeak != INVALID_HANDLE_VALUE)
			{
				_CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
				_CrtSetReportFile(_CRT_WARN, s_hLeak);
			}
		}
	}	// LeakDumpToFile
	GetViewHandle();
	while(InitializeDB() == FALSE)
	{
		if(AfxMessageBox(GetMsgLangDef(_T("DB 접속에 실패했습니다. 재시도 하시겠습니까?")), MB_OKCANCEL) == IDOK)
		{
			continue;
		}
		return FALSE;
	}

	//if(InitializeDB() == FALSE){	return FALSE;	}

	////수정 헝가리->중국
	//if(m_WH_TYP == _T("10"))
	//{
	//	if (!m_layout.LoadXml(ECS_LAYOUT_FILE, m_strKioskNo))	{return FALSE;}
	//	m_layout.m_enLayout = EN_LFC_G;
	//}

	int i = 0;
//	char szPath[_MAX_PATH] = {0};
	g_strEcsPath = GetExeFolder();   // [LGLS 2026-09-09] 실행 파일 폴더 고정

	// [LGLS 2026-12-04] 공통 설정은 로그인 창(읽기전용 계정 판정)보다 먼저 읽는다. 이후에는 수집 스레드가 3초마다 읽는다.
	CLib::OptLoad(m_pUrmDBAccess->m_pAdoDB);

	int nTabCount = ::GetPrivateProfileInt(_T("COMMON"), _T("TabCount"), 1, ECS_INI_FILE);
	g_nPlcCount = 0;
	g_nTabCount = nTabCount;

	for (i = 0 ; i < nTabCount ; i++)
	{
		CEcsLayout* pEcsLayout = new CEcsLayout();

		CString strLayOutFilePath;
		// [LGLS 2026-09-10] ".\" 는 현재 디렉터리다. 재부팅 뒤 세션 복원처럼
		//   작업 폴더가 다르게 뜨면 레이아웃을 못 찾고, 그 오류를 알리려던
		//   CXmlDom::SetErrorMessage 에서 죽었다(Ecs20260910_003352.RPT).
		strLayOutFilePath.Format(_T("%s\\EcsLayout%d.xml"), g_strEcsPath, i + 1);

		if (!pEcsLayout->LoadXml(strLayOutFilePath, m_strKioskNo))
		{
			AfxMessageBox(pEcsLayout->m_strLog);
			continue;
		}

		m_pEcsLayOuts.Add(pEcsLayout);
	}

	// [LGLS 2026-09-09] 레이아웃에 그려 둔 범례 견본에 설정 색을 칠한다.
	ApplyLegendColors();

	
	CEcsDefine define(this);
	if (!define.ParseXml())
	{
		AfxMessageBox(define.GetErrorMessage());
		return FALSE;
	}

	//kdh
	Global.LoadBitmaps();
	Global.LoadIcons();
	Global.SetRGB(IDX_RGB_MASK, RGB(255,0,255));
	Global.SetRGB(IDX_RGB_BACKGROUND, RGB(255,255,255));
	Global.SetRGB(IDX_RGB_FONT, RGB(51,51,51));
	Global.SetRGB(IDX_RGB_FONT_CAPTION, RGB(0,0,0));
	Global.SetRGB(IDX_RGB_FONT_CAPTION_INACTIVE, RGB(178,178,178));
	Global.SetFont(IDX_FONT_SMALL, _T("Arial"), 8);
	Global.SetFont(IDX_FONT_MEDIUM, _T("Arial"), 9);
	Global.SetFont(IDX_FONT_LARGE, _T("Arial"), 11, TRUE);
	AddWindowFontRegistry();
	Global.InitializeIcon();
	
	
	m_pLoginDlg = new CSystemLoginDlg(this);
	while(m_pLoginDlg->InitializeUser() == FALSE)
	{
		if (AfxMessageBox(GetMsgLangDef(_T("종료하시겠습니까?")), MB_OKCANCEL) == IDOK)
			return FALSE;
	}

	m_pLang = new CLang();

	InitializeLang();
	InitializeErrorMst();
	m_nFireCollect = 1;
	m_bTrans = false;

	return TRUE;
}

CSC_DATA* CEcsDoc::GetSC_DATA(CString strSC_NO)
{
	CString strScKey;
	CString strValue;
	CEquipment* pEqp = NULL;
	for(POSITION pPosSc = m_MapEqps.GetStartPosition(); pPosSc != NULL; )
	{
		CScPair* pSc = NULL;
		m_MapEqps.GetNextAssoc(pPosSc, strScKey, pEqp);
		if(pEqp->m_enKind != CEquipment::enSC){continue;};
		pSc = (CScPair*)pEqp;	
		CSC_DATA* pSC_DATA = pSc->m_pInfo->m_MapSC_DATA[strSC_NO];
		if(pSC_DATA != NULL)
			return pSC_DATA;
	}
	return NULL;	
}

CSC_DATA* CEcsDoc::GetSC_DATA(int nSC_NO)
{	
	CString strSC_NO;
	strSC_NO.Format(_T("%05s"), nSC_NO);
	CString strScKey;
	CString strValue;
	CEquipment* pEqp = NULL;
	for(POSITION pPosSc = m_MapEqps.GetStartPosition(); pPosSc != NULL; )
	{
		CScPair* pSc = NULL;
		m_MapEqps.GetNextAssoc(pPosSc, strScKey, pEqp);
		if(pEqp->m_enKind != CEquipment::enSC){continue;};
		pSc = (CScPair*)pEqp;	
		CSC_DATA* pSC_DATA = pSc->m_pInfo->m_MapSC_DATA[strSC_NO];
		if(pSC_DATA != NULL)
			return pSC_DATA;
	}
	return NULL;	
}

CRTV_DATA* CEcsDoc::GetRTV_DATA(CString strRTV_NO)
{	
	CString strRtvKey;
	CString strValue;
	CEquipment* pEqp = NULL;
	for(POSITION pPosRtv = m_MapEqps.GetStartPosition(); pPosRtv != NULL; )
	{
		CRtv* pRtv = NULL;
		m_MapEqps.GetNextAssoc(pPosRtv, strRtvKey, pEqp);
		if(pEqp->m_enKind != CEquipment::enRTV){continue;};
		pRtv = (CRtv*)pEqp;	
		CRTV_DATA* pRtv_DATA = pRtv->m_pInfo->m_MapRTV_DATA[strRTV_NO];
		if(pRtv_DATA != NULL)
			return pRtv_DATA;
	}
	return NULL;	
}

CRTV_DATA* CEcsDoc::GetRTV_DATA(int nRTV_NO)
{	
	CString strRTV_NO;
	strRTV_NO.Format(_T("%05s"), nRTV_NO);
	CString strRtvKey;
	CString strValue;
	CEquipment* pEqp = NULL;
	for(POSITION pPosRtv = m_MapEqps.GetStartPosition(); pPosRtv != NULL; )
	{
		CRtv* pRtv = NULL;
		m_MapEqps.GetNextAssoc(pPosRtv, strRtvKey, pEqp);
		if(pEqp->m_enKind != CEquipment::enRTV){continue;};
		pRtv = (CRtv*)pEqp;	
		CRTV_DATA* pRtv_DATA = pRtv->m_pInfo->m_MapRTV_DATA[strRTV_NO];
		if(pRtv_DATA != NULL)
			return pRtv_DATA;
	}
	return NULL;	
}

CTrackInfo* CEcsDoc::GetTrackInfoNew(CString strTrackNo)
{
	// pEN_KIND, m_strThreadNo
	CString strCvKey;
	CString strValue;
	CTrackInfo* pTrackInfo = NULL;
	CEquipment* pEqp = NULL;
	CCv* pCv = NULL;
	for(POSITION pPosCv = m_MapEqps.GetStartPosition(); pPosCv != NULL; )
	{
		m_MapEqps.GetNextAssoc(pPosCv, strCvKey, pEqp);
		if(pEqp->m_enKind != CEquipment::enCV){continue;};
		pCv = (CCv*)pEqp;	
		pTrackInfo = pCv->m_pInfo->m_MapTrackInfo[strTrackNo];
		if(pTrackInfo != NULL)
			return pTrackInfo;
	}
	return NULL;	
}

CTrackInfo* CEcsDoc::GetTrackInfoNew(int nTrackNo)
{
	// pEN_KIND, m_strThreadNo
	CString strTrackNo;
	strTrackNo.Format(_T("%05d"), nTrackNo);
	CString strCvKey;
	CString strValue;
	CTrackInfo* pTrackInfo = NULL;
	CEquipment* pEqp = NULL;
	CCv* pCv = NULL;
	for(POSITION pPosCv = m_MapEqps.GetStartPosition(); pPosCv != NULL; )
	{
		m_MapEqps.GetNextAssoc(pPosCv, strCvKey, pEqp);
		if(pEqp->m_enKind != CEquipment::enCV){continue;};
		pCv = (CCv*)pEqp;	
		pTrackInfo = pCv->m_pInfo->m_MapTrackInfo[strTrackNo];
		if(pTrackInfo != NULL)
			return pTrackInfo;
	}
	return NULL;	
}

void CEcsDoc::AddWindowFontRegistry()  //보류4 font path 지정할것
{
	TCHAR chrFileName[500];
	GetModuleFileName(NULL, chrFileName, MAX_PATH);
	CString strAppPath = _T("");
	strAppPath.Format(_T("%s"),chrFileName);
	CString strExtensionCHIN = _T(".ttc");
	CString strExtension = _T(".ttf");
	CString strExtensionINI = _T(".ini");

	CString strFullPath = Global.GetConcatPath(strAppPath.Left(strAppPath.ReverseFind('\\')) + _T("\\rc_resource\\font\\"), _T("font"), strExtensionINI);
	CString strValue = CLib::GetIniStringFromPath_FONT_LOAD(strFullPath, _T("fontname"), (int)EN_KOR);
	strValue += strExtension;
	Global.RegistryFont(strValue);
	strFullPath = Global.GetConcatPath(strAppPath.Left(strAppPath.ReverseFind('\\')) + _T("\\rc_resource\\font\\"), _T("font"), strExtensionINI);
	strValue = CLib::GetIniStringFromPath_FONT_LOAD(strFullPath, _T("fontname"), (int)EN_ENG);
	strValue += strExtension;
	Global.RegistryFont(strValue);
	strFullPath = Global.GetConcatPath(strAppPath.Left(strAppPath.ReverseFind('\\')) + _T("\\rc_resource\\font\\"), _T("font"), strExtensionINI);
	strValue = CLib::GetIniStringFromPath_FONT_LOAD(strFullPath, _T("fontname"), (int)EN_HUN);
	strValue += strExtension;
	Global.RegistryFont(strValue);
	strFullPath = Global.GetConcatPath(strAppPath.Left(strAppPath.ReverseFind('\\')) + _T("\\rc_resource\\font\\"), _T("font"), strExtensionINI);
	strValue = CLib::GetIniStringFromPath_FONT_LOAD(strFullPath, _T("fontname"), (int)EN_CHIN);
	strValue += strExtensionCHIN;
	Global.RegistryFont(strValue);
}

// [LGLS 2026-09-08] 기본 사용자 / 읽기전용 계정 (Ecs.ini [USER])
//   종전에는 "LFC" 가 코드에 박혀 있어, 기동하면 항상 LFC(읽기전용)로 자동 로그인됐다.
//   현장에서 쓰는 계정만 두고 싶을 때 INI 로 바꿀 수 있게 뺀다.
CString CEcsDoc::GetDefaultUserId()
{
	TCHAR szTemp[_MAX_PATH] = {0};
	::GetPrivateProfileString(_T("USER"), _T("DEFAULT_ID"), _T("LGLS"), szTemp, _MAX_PATH, ECS_INI_FILE);
	CString str(szTemp); str.Trim();
	return str;
}

CString CEcsDoc::GetDefaultUserPw()
{
	TCHAR szTemp[_MAX_PATH] = {0};
	::GetPrivateProfileString(_T("USER"), _T("DEFAULT_PW"), _T("LGLS"), szTemp, _MAX_PATH, ECS_INI_FILE);
	CString str(szTemp); str.Trim();
	return str;
}

BOOL CEcsDoc::IsViewOnlyId(CString pstrId)
{
	CString strView = CLib::OptStr(_T("USER"), _T("VIEW_ONLY_ID"), _T("LFC")); strView.Trim();
	pstrId.Trim();
	if (strView.IsEmpty()) return FALSE;
	return (pstrId.CompareNoCase(strView) == 0) ? TRUE : FALSE;
}

BOOL CEcsDoc::FreeUserInfo()
{
	if(IsLogin() == TRUE && IsViewOnlyId(m_strId) == FALSE)//ONLY_VIEW
	{
		CString strValue = _T("");
		strValue.Format(_T("ID : %s LOGIN ALREADY. GOING TO LOGOUT?"), m_strId);
		if(AfxMessageBox(GetMsgLangDef(strValue), MB_YESNO) == IDYES)
		{
			m_strId = _T("");
		}
		else{ return FALSE; };
	}

	m_strId = _T("");
	if(m_pUserInfo.GetCount() >= 1)
	{
		for( POSITION pos = m_pUserInfo.GetStartPosition(); pos != NULL; )
		{
			CString strKey;
			CPermission* pPermission = NULL;
			m_pUserInfo.GetNextAssoc(pos, strKey, pPermission);
			if(pPermission != NULL){ delete pPermission; }
		}
		m_pUserInfo.RemoveAll();
	}

	return TRUE;
}

BOOL CEcsDoc::IsLogin()
{
	CString strValue = _T("");
	if(m_strId != _T(""))
	{
		return TRUE;
	}
	return FALSE;
}

void CEcsDoc::InitilizeUserInfo(CString pstrId, int &pnRowCnt)
{
	if(FreeUserInfo() == FALSE)
	{
		return;
	}

	CString strId = pstrId;
	CString strSql;
	CString strMessage = _T("");
	int nRowCnt = -1;

	strSql.Format(_T("  SELECT UG.GRP_CD, UGW.WIN_ID, UGW.SEL_YN, UGW.UPD_YN, DEL_YN, INS_YN, PRT_YN, EXE_YN, DOWN_YN, WIN_VIEW_YN  \n")
				  _T("    FROM USER_GRP_WIN UGW JOIN USER_GRP UG \n")
				  _T("      ON UGW.GRP_CD = UG.GRP_CD			 \n")
				  _T(" 	  JOIN USER_MST UM						 \n")
				  _T("      ON UG.GRP_LEVEL = UM.GRP_CD			 \n")
				  _T("   WHERE UM.USER_ID = '%s'	order by UGW.WIN_ID		 \n"), strId);

	_RecordsetPtr pRsptUser = GetSelectQryRecordsetPtr(strSql, nRowCnt, strMessage);  NULL;
	CRecordSetWrap* pRswUser = new CRecordSetWrap(pRsptUser); 
	CString test;
	pnRowCnt = nRowCnt;
	if(nRowCnt > 1)
	{
		m_pUserInfo.InitHashTable(nRowCnt);
		pRswUser->MoveFirst();
		for(int nIdxForUser = 0; nIdxForUser < nRowCnt; nIdxForUser++)
		{
			test += pRswUser->GetItem(_T("WIN_ID")) + _T("\n");

			CPermission* pPermission = new CPermission();

			m_pUserInfo.SetAt(pRswUser->GetItem(_T("WIN_ID")), pPermission);
			
			pPermission->m_ArrPerm[EN_PERM::SEL_YN] =        (pRswUser->GetItem(_T("SEL_YN")) == _T("Y")) ? TRUE : FALSE;
			pPermission->m_ArrPerm[EN_PERM::UPD_YN] =                (pRswUser->GetItem(_T("UPD_YN")) == _T("Y")) ? TRUE : FALSE;
			pPermission->m_ArrPerm[EN_PERM::DEL_YN] =                  (pRswUser->GetItem(_T("DEL_YN")) == _T("Y"))  ? TRUE : FALSE;
			pPermission->m_ArrPerm[EN_PERM::INS_YN] =                  (pRswUser->GetItem(_T("INS_YN")) == _T("Y"))  ? TRUE : FALSE;
			pPermission->m_ArrPerm[EN_PERM::PRT_YN] =                  (pRswUser->GetItem(_T("PRT_YN")) == _T("Y"))  ? TRUE : FALSE;
			pPermission->m_ArrPerm[EN_PERM::EXE_YN] =                  (pRswUser->GetItem(_T("EXE_YN")) == _T("Y"))  ? TRUE : FALSE;
			pPermission->m_ArrPerm[EN_PERM::DOWN_YN] =                        (pRswUser->GetItem(_T("DOWN_YN")) == _T("Y"))  ? TRUE : FALSE;
			pPermission->m_ArrPerm[EN_PERM::WIN_VIEW_YN] =  (pRswUser->GetItem(_T("WIN_VIEW_YN")) == _T("Y"))  ? TRUE : FALSE;
		
			pRswUser->MoveNext();

			// [LGLS] (버그 수정) 맵에 저장한 권한 객체를 여기서 delete 하면 맵 전체가
			//        dangling 포인터가 되어 설비 클릭(Permission 조회) 시 AV 발생.
			//        해제는 FreeUserInfo() 가 일괄 수행한다.
		}
	}
	delete pRswUser;
}

_RecordsetPtr CEcsDoc::GetSelectQryRecordsetPtr(CString pStrSql, int &pnRowCnt, CString &pStrMessage)
{
	if(IsConnectDB(m_pUrmDBAccess) == FALSE){ return FALSE; };
	return m_pUrmDBAccess->m_pAdoDB->SelectSqlForThread_RecordSet(pStrSql, pnRowCnt, pStrMessage);
}


// [LGLS 2026-09-10] 조회 실패 기록. 같은 내용은 1분에 한 번만 남긴다.
//   <실행폴더>\LOG\ECS_SQL_yyyyMMdd.log
static void ReportSqlFail(const CString& strSql, const CString& strMsg)
{
	if (strMsg.IsEmpty()) return;

	static CCriticalSection s_cs;
	static CMapStringToPtr  s_mapLast;
	CSingleLock lock(&s_cs, TRUE);

	CString strKey = strMsg.Left(80);
	void* pv = NULL;
	DWORD dwNow = ::GetTickCount();
	if (s_mapLast.Lookup(strKey, pv))
	{
		DWORD dwPrev = (DWORD)(DWORD_PTR)pv;
		if ((dwNow - dwPrev) < 60 * 1000) return;
	}
	s_mapLast.SetAt(strKey, (void*)(DWORD_PTR)dwNow);

	try
	{
		CString strDir = g_strEcsPath + _T("\\LOG");
		::CreateDirectory(strDir, NULL);
		CTime tm = CTime::GetCurrentTime();
		CString strPath;
		strPath.Format(_T("%s\\ECS_SQL_%s.log"), (LPCTSTR)strDir, (LPCTSTR)tm.Format(_T("%Y%m%d")));
		CStdioFile f;
		if (f.Open(strPath, CFile::modeCreate | CFile::modeNoTruncate | CFile::modeWrite | CFile::typeText))
		{
			f.SeekToEnd();
			CString strOne = strSql;
			strOne.Replace(_T("\r\n"), _T(" "));
			strOne.Replace(_T("\n"), _T(" "));
			strOne.Replace(_T("\t"), _T(" "));
			CString strM = strMsg;
			strM.Replace(_T("\r\n"), _T(" / "));
			strM.Replace(_T("\n"), _T(" / "));
			CString strLine;
			strLine.Format(_T("[%s] %s\n   SQL: %s\n"),
				(LPCTSTR)tm.Format(_T("%Y-%m-%d %H:%M:%S")), (LPCTSTR)strM, (LPCTSTR)strOne.Left(400));
			f.WriteString(strLine);
			f.Close();
		}
	}
	catch (CFileException* e) { e->Delete(); }
	catch (...) { }
}

_RecordsetPtr CEcsDoc::GetSelectQryRecordsetPtr_DLG(CString pStrSql, int &pnRowCnt, CString &pStrMessage)
{
	if(IsConnectDB(m_pDlgUrmDBAccess) == FALSE){ return FALSE; };
	_RecordsetPtr rs = m_pDlgUrmDBAccess->m_pAdoDB->SelectSqlForThread_RecordSet(pStrSql, pnRowCnt, pStrMessage);
	ReportSqlFail(pStrSql, pStrMessage);	// [LGLS 2026-09-10] 실패한 조회를 찾기 위해
	return rs;
}


void CEcsDoc::InitializeLang()
{
	int nRowCnt = -1;
	CString strSql = m_pLang->GetQrySelect();
	CString strMessage = _T("");
	CStringList strList;
	_RecordsetPtr pRsptr = m_pUrmDBAccess->m_pAdoDB->SelectSqlForThread_RecordSet(strSql, nRowCnt, strMessage);
	if(nRowCnt <= 0){	return;	 }
	CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

	CString strFROM_LANG, strTO_LANG_E, strTO_LANG_H, strTO_LANG_C;
	m_pLang->InitializeLangs(nRowCnt);
	pRsw->MoveFirst(); 
	for(int nIdxFor = 0; nIdxFor < nRowCnt; nIdxFor++)
	{
		strFROM_LANG = pRsw->GetItem(_T("FROM_LANG"));
		strTO_LANG_E = pRsw->GetItem(_T("TO_LANG_E"));
		strTO_LANG_H = pRsw->GetItem(_T("TO_LANG_H"));
		strTO_LANG_C = pRsw->GetItem(_T("TO_LANG_C"));
		if(strFROM_LANG == _T("작업구분"))
		{

			int a = 0;
		}
		ST_LANG* st_LANG = new ST_LANG();
		m_pLang->MallocLPWSTR(strFROM_LANG, st_LANG->m_Key);
		m_pLang->MallocLPWSTR(strFROM_LANG, st_LANG->m_ArrLang[EN_LANG::EN_KOR]);
		m_pLang->MallocLPWSTR(strTO_LANG_E, st_LANG->m_ArrLang[EN_LANG::EN_ENG]);
		m_pLang->MallocLPWSTR(strTO_LANG_H, st_LANG->m_ArrLang[EN_LANG::EN_HUN]);
		m_pLang->MallocLPWSTR(strTO_LANG_C, st_LANG->m_ArrLang[EN_LANG::EN_CHIN]);
		m_pLang->AddLangs(strFROM_LANG, st_LANG);
		pRsw->MoveNext();

		//delete st_LANG;
	}
 	delete pRsw;
}

void CEcsDoc::GetViewHandle()
{
	CView* pView = GetViewObject();
	ASSERT(pView != NULL);
	if (pView == NULL)	return;

	m_hWndView = pView->m_hWnd;
}

CView* CEcsDoc::GetViewObject()
{
	POSITION pos = GetFirstViewPosition();
	ASSERT(pos != NULL);

	if(pos == NULL)
		return NULL;

	return GetNextView(pos);
}


void CEcsDoc::OnMenuClick_VIEW_RACK()
{
	// [LGLS 2026-08-05 재적용] 재고정보(ViewRackDlg) 삭제 - 무동작
}

BOOL CEcsDoc::IsPermissionDlg(CString pStr)
{
// 	CPermission* pPermission = NULL;
// 	m_pUserInfo.Lookup(pStr, pPermission);
// 	if(pPermission == NULL || pPermission->m_ArrPerm[EN_PERM::SEL_YN] == FALSE)
// 	{	
// 		return FALSE;
// 	}
	
	return TRUE;
}


// ---------------------------------------------------------------------------
// [LGLS 2026-09-09] 범례 색 적용
//
//   범례는 레이아웃(EcsLayout1.xml) 안에 표로 그려져 있고, 색 견본 칸은
//   CID 90009xxx 로 잡아 두었다. 그 칸들을 CConfig 의 실제 설정 색으로 칠한다.
//     90009001~020 : C/V 작업색·상태색 (사각 견본)
//     90009101~103 : S/C·RGV 상태  = rv 컨트롤의 포크 색
//     90009201~205 : S/C·RGV 레일  = rv 컨트롤의 레일 색
//
//   견본 칸 안에는 번호(1~20)가 찍히므로, 색이 어두우면 글자를 흰색으로 바꾼다.
// ---------------------------------------------------------------------------
static void PfSetLegendBox(CEcsDoc* pDoc, LPCTSTR pszCID, COLORREF clr)
{
	if (pDoc == NULL) return;
	CString strCID = pszCID;
	CDciControl* pCtl = pDoc->GetDciControl_FindAllLayout(strCID);
	if (pCtl == NULL) return;

	// 트랙 컨트롤(입고대/출고대/HS/일시정지)은 상태색이 바탕이 아니라 모양 아이템에 칠해진다.
	//   (TrackInfo 가 m_items[i].m_clrItem 에 넣는 것과 같은 규격)
	CDciTrackCtrl* pTr = dynamic_cast<CDciTrackCtrl*>(pCtl);
	if (pTr != NULL && pTr->m_items.GetSize() > 0)
	{
		for (int i = 0; i < pTr->m_items.GetSize(); i++)
			pTr->m_items[i].m_clrItem = clr;
		pCtl->m_clrBgColor = LIGHT_GRAY;      // 트랙 바탕은 평상시 색
		pCtl->m_nBgMode    = OPAQUE;
		pCtl->m_clrFgColor = RGB(0, 0, 0);
		return;
	}

	pCtl->m_clrBgColor = clr;
	pCtl->m_nBgMode    = OPAQUE;

	// 밝기(ITU-R BT.601)로 글자색을 정한다 - 어두운 배경에 검은 글자는 안 보인다.
	int nLum = (299 * GetRValue(clr) + 587 * GetGValue(clr) + 114 * GetBValue(clr)) / 1000;
	pCtl->m_clrFgColor = (nLum < 128) ? RGB(255, 255, 255) : RGB(0, 0, 0);
}

static void PfSetLegendRv(CEcsDoc* pDoc, LPCTSTR pszCID, COLORREF clrRail, COLORREF clrFork, BOOL bFork)
{
	if (pDoc == NULL) return;
	CString strCID = pszCID;
	CDciControl* pCtl = pDoc->GetDciControl_FindAllLayout(strCID);
	if (pCtl == NULL) return;

	CDciRvCtrl* pRv = dynamic_cast<CDciRvCtrl*>(pCtl);
	if (pRv == NULL) return;

	if (bFork)
	{
		// 상태 견본 : 포크(본체)만 그 색, 레일은 기본 회색
		pRv->m_clrFork  = clrFork;
		pRv->m_clrFork1 = clrFork;
		pRv->m_clrFork2 = clrFork;
		pRv->m_clrRail  = DARK_GRAY;
	}
	else
	{
		// 레일 견본 : 레일만 그 색, 포크는 기본 회색
		pRv->m_clrRail  = clrRail;
		pRv->m_clrFork  = LIGHT_GRAY;
		pRv->m_clrFork1 = LIGHT_GRAY;
		pRv->m_clrFork2 = LIGHT_GRAY;
	}
	pRv->SetExtraTextSafe(_T(" "), RGB(0, 0, 0));   // 견본에는 작업번호를 찍지 않는다
}

// [LGLS 2026-09-17] 작업대 명칭(스태틱) 글자색. clr2 != CLR_INVALID 이면 '|' 뒤쪽 글자를 clr2 로 그린다.
static void PfSetStationLabel(CEcsDoc* pDoc, LPCTSTR pszCID, COLORREF clr1, COLORREF clr2)
{
	if (pDoc == NULL) return;
	CString strCID = pszCID;
	CDciControl* pCtl = pDoc->GetDciControl_FindAllLayout(strCID);
	if (pCtl == NULL) return;
	pCtl->m_clrFgColor = clr1;
	CDciStaticCtrl* pSt = dynamic_cast<CDciStaticCtrl*>(pCtl);
	if (pSt != NULL) pSt->m_clrFgColor2 = clr2;
}

void CEcsDoc::ApplyLegendColors()
{
	if (m_pConfig == NULL) return;
	CConfig* p = m_pConfig;

	// --- C/V 작업 색상 (1~5) / 반자동 (6~10)
	PfSetLegendBox(this, _T("90009001"), p->m_clrUSER_COLOR_STO);
	PfSetLegendBox(this, _T("90009002"), p->m_clrUSER_COLOR_RET);
	PfSetLegendBox(this, _T("90009003"), p->m_clrUSER_COLOR_MOVE);
	PfSetLegendBox(this, _T("90009004"), p->m_clrUSER_COLOR_RTR);
	PfSetLegendBox(this, _T("90009005"), p->m_clrUSER_COLOR_ATA);
	PfSetLegendBox(this, _T("90009006"), p->m_clrUSER_COLOR_SEMI_STO);
	PfSetLegendBox(this, _T("90009007"), p->m_clrUSER_COLOR_SEMI_RET);
	PfSetLegendBox(this, _T("90009008"), p->m_clrUSER_COLOR_SEMI_MOVE);
	PfSetLegendBox(this, _T("90009009"), p->m_clrUSER_COLOR_SEMI_RTR);
	PfSetLegendBox(this, _T("90009010"), p->m_clrUSER_COLOR_SEMI_ATA);

	// --- C/V 상태 (11~20)
	PfSetLegendBox(this, _T("90009011"), p->m_clrUSER_COLOR_STN_STO);
	PfSetLegendBox(this, _T("90009012"), p->m_clrUSER_COLOR_STN_RET);
	PfSetLegendBox(this, _T("90009013"), p->m_clrUSER_COLOR_HS_STO);
	PfSetLegendBox(this, _T("90009014"), p->m_clrUSER_COLOR_HS_RET);
	PfSetLegendBox(this, _T("90009015"), p->m_clrUSER_COLOR_SUSPEND);
	PfSetLegendBox(this, _T("90009016"), p->m_clrUSER_COLOR_ERROR);
	PfSetLegendBox(this, _T("90009017"), p->m_clrUSER_COLOR_MANUAL);
	PfSetLegendBox(this, _T("90009018"), p->m_clrUSER_COLOR_DISCONNECT);
	PfSetLegendBox(this, _T("90009019"), p->m_clrUSER_COLOR_CV_SEARCH);
	PfSetLegendBox(this, _T("90009020"), p->m_clrUSER_COLOR_TRACKING);   // [LGLS 2026-09-12] 작업번호 있음(화물 없이 트래킹만 남은 트랙)

	// --- S/C·RGV 상태 = 포크 색 (ScInfo/RtvInfo GetForkColor1 기준)
	PfSetLegendRv(this, _T("90009101"), 0, LEGEND_IDLE_GRAY,           TRUE);   // 작업없음(정상)
	PfSetLegendRv(this, _T("90009102"), 0, p->m_clrUSER_COLOR_MANUAL,  TRUE);   // 미가동(수동)
	PfSetLegendRv(this, _T("90009103"), 0, p->m_clrUSER_COLOR_ERROR,   TRUE);   // 에러

	// --- S/C·RGV 레일 색 (GetRailColor 기준)
	PfSetLegendRv(this, _T("90009201"), p->m_clrUSER_COLOR_STO_SUSPEND, 0, FALSE);  // 입고 금지
	PfSetLegendRv(this, _T("90009202"), p->m_clrUSER_COLOR_RET_SUSPEND, 0, FALSE);  // 출고 금지
	PfSetLegendRv(this, _T("90009203"), p->m_clrUSER_COLOR_ALL_SUSPEND, 0, FALSE);  // 입출고 정지
	PfSetLegendRv(this, _T("90009204"), p->m_clrUSER_COLOR_RAIL_ERROR,  0, FALSE);  // 에러
	PfSetLegendRv(this, _T("90009205"), p->m_clrUSER_COLOR_SC_INVK,     0, FALSE);  // 작업중

	// --- [LGLS 2026-09-17] 작업대 명칭 글자색 = 범례 작업 색상 (사용자 지시)
	//   입고대 = 입고색, 출고대 = 출고색, 입출고대(101) = 핑크 고정. (두 색 글자 기능은 DciLib 에 남겨 둔다)
	//   90000701 103 제품 입고대(TR#24)      90000702 104 원부자재 불출대(TR#26)
	//   90000703 102 피킹 작업대(출고대, TR#29)  90000704 102 피킹 작업대(입고대, TR#30)
	//   90000705 101 외부 전용 입출고대(TR#22)
	PfSetStationLabel(this, _T("90000701"), p->m_clrUSER_COLOR_STO, CLR_INVALID);
	PfSetStationLabel(this, _T("90000702"), p->m_clrUSER_COLOR_RET, CLR_INVALID);
	PfSetStationLabel(this, _T("90000703"), p->m_clrUSER_COLOR_RET, CLR_INVALID);
	PfSetStationLabel(this, _T("90000704"), p->m_clrUSER_COLOR_STO, CLR_INVALID);
	PfSetStationLabel(this, _T("90000705"), RGB(255, 0, 255), CLR_INVALID);	// 101 입출고대 = 핑크 고정 (사용자 지시)
}

CDciControl* CEcsDoc::GetDciControl_FindAllLayout(CString& strCID)
{
	CEcsView* pView = (CEcsView*)GetViewObject();
	if(pView == NULL){ return NULL;};

	CDciControl* pDciControl = NULL; //보류4

	int nLast = 2;

	if(m_WH_TYP == _T("10"))
		nLast = EN_CHIN_LAST;
		
	for(int nIdxLayout = (EN_CHIN_INIT + 1); nIdxLayout < nLast; nIdxLayout++)
	{
		pDciControl = GetLayout_PARM((EN_LAYOUT)nIdxLayout)->GetDciControl(strCID);
		if(pDciControl != NULL){break;}
	}
	//pDciControl = GetSelectedLayout()->GetDciControl(strCID);
	return pDciControl;
}

CDciControl* CEcsDoc::GetDciControl_FindAllLayout(CString& strCID, int& nLayoutNo)
{
	CEcsView* pView = (CEcsView*)GetViewObject();
	if(pView == NULL){ return NULL;};

	CDciControl* pDciControl = NULL; //보류4

	int nLast = 2;

	if(m_WH_TYP == _T("10"))
		nLast = EN_CHIN_LAST;

	for(int nIdxLayout = (EN_CHIN_INIT + 1); nIdxLayout < nLast; nIdxLayout++)
	{
		pDciControl = GetLayout_PARM((EN_LAYOUT)nIdxLayout)->GetDciControl(strCID);
		if(pDciControl != NULL)
		{
			nLayoutNo = nIdxLayout;
			break;
		}
	}
	//pDciControl = GetSelectedLayout()->GetDciControl(strCID);
	return pDciControl;
}

CDciControl* CEcsDoc::GetDciControl(CString& strCID)
{
	CEcsView* pView = (CEcsView*)GetViewObject();
	if(pView == NULL){ return NULL;};

	CDciControl* pDciControl = NULL; //보류4
//	pDciControl = GetDciControl_FindAllLayout(strCID);

//	return pDciControl;

	
	int nLayoutCnt = m_pEcsLayOuts.GetSize();
	for (int i=0;i<nLayoutCnt;i++)
	{
		CEcsLayout * pEcsLayout = m_pEcsLayOuts[i];

		if (pEcsLayout == NULL)
			continue;

		if (pEcsLayout->GetDciControl(strCID) != NULL)
			return pEcsLayout->GetDciControl(strCID);
	}

	return NULL;
	//*/

}

void CEcsDoc::EnterBlcokingSection()
{
	CEcsDoc::m_csLockSyncThread.Lock();
}

void CEcsDoc::LeaveBlcokingSection()
{
	CEcsDoc::m_csLockSyncThread.Unlock();
}


void CEcsDoc::UpdateRibbonLang()
{
	CMainFrame* pWnd = (CMainFrame*)AfxGetMainWnd();
	if(pWnd == NULL)
		return;
	::PostMessage(pWnd->m_hWnd, WM_USER_LANG_NOTIFY, 0, (LPARAM)this);
}


CEcsLayout* CEcsDoc::GetLayout_PARM(EN_LAYOUT penLAYOUT)
{
	//if(penLAYOUT == EN_LFC_G && m_WH_TYP == _T("10"))
	//{ 
	//	return &m_layout;
	//}

	//CArray<CEcsLayout*, CEcsLayout*> m_pEcsLayOuts;

	int nLayoutCnt = m_pEcsLayOuts.GetSize();
	for (int i=0;i<nLayoutCnt;i++)
	{
		CEcsLayout * pEcsLayout = m_pEcsLayOuts[i];

		if (pEcsLayout == NULL)
			continue;

		return pEcsLayout;

		//if (pEcsLayout->GetDciControl(strCID) != NULL)
		//	return pEcsLayout->GetDciControl(strCID);
	}

	return NULL;
}


CEcsLayout* CEcsDoc::GetSelectedLayout()
{
	////LFC G동
	//if(m_enSelectedLayout == EN_LFC_G && m_WH_TYP == _T("10"))
	//{
	//	return &m_layout;
	//}

	int nLayoutCnt = m_pEcsLayOuts.GetSize();
	for (int i=0;i<nLayoutCnt;i++)
	{
		CEcsLayout * pEcsLayout = m_pEcsLayOuts[i];

		if (pEcsLayout == NULL)
			continue;

		return pEcsLayout;

		//if (pEcsLayout->GetDciControl(strCID) != NULL)
		//	return pEcsLayout->GetDciControl(strCID);
	}

	return NULL;

	//return &m_layout;
}

CString CEcsDoc::GetDefineXmlPATH()
{
	if(m_WH_TYP == "10")
	{ 
		return ECS_DEFINE_FILE; 
	}

	/*else if(m_WH_TYP == "20"){ return ECS_DEFINE_FILE_HUN_CMPROD; }
	else if(m_WH_TYP == "30"){ return ECS_DEFINE_FILE_CHIN_HWASUNG; }
	else if(m_WH_TYP == "40"){ return ECS_DEFINE_FILE_CHIN_CMPROD; }*/

	return ECS_DEFINE_FILE;
}

BOOL CEcsDoc::IsAlliveCollectDB()
{
	if(m_pCollectDB == NULL){ m_pCollectDB = new CCollectDB(this);};
	return m_pCollectDB->IsAllive();
}

void CEcsDoc::AlliveCollectDB()
{
	m_pCollectDB->StartDoWork();
}

BOOL CEcsDoc::IsAlliveCollectRequest()
{
	if(m_pCollectRequest == NULL){ m_pCollectRequest = new CCollectDataList(this);};
	return m_pCollectRequest->IsAllive();
}

void CEcsDoc::AlliveCollectRequest()
{
	m_pCollectRequest->StartDoWork();
}

void CEcsDoc::UpdateJOB_MST()
{
	if(m_CollectJOB_MST.m_bRequest == FALSE){	m_CollectJOB_MST.m_bRequest = TRUE;	}else{	return;	};
	m_CollectJOB_MST.m_strWH_TYP = m_WH_TYP;
}

void CEcsDoc::InitializeErrorMst()
{
	m_pErrorMst = new CErrorMst(this);
	//if(m_pUrmDB == NULL){ return; };
	
	CString strMessage;
	int nRowCnt = -1;
	CString strSql = m_pErrorMst->GetQrySelect();
	_RecordsetPtr pRspError = m_pUrmDBAccess->m_pAdoDB->SelectSqlForThread_RecordSet(strSql, nRowCnt, strMessage);
	CRecordSetWrap* pRswError = new CRecordSetWrap(pRspError); 
	// [LGLS 2026-09-21] ADO forward-only 커서는 RecordCount 가 -1 이라 nRowCnt > 1 조건이 늘 거짓이었다
	//   → 코드표가 빈 채로 떠서 상태창 에러 칸에 코드만 나오던 결함. 행 수에 기대지 않고 EOF 까지 읽는다.
	int nLoaded = 0;
	if(pRspError != NULL && nRowCnt != 0)
	{
		m_pErrorMst->m_Map->InitHashTable((nRowCnt > 1) ? nRowCnt : 1021);
		// MoveFirst 는 부르지 않는다 - 서버측 forward-only 커서는 뒤로 못 가서 _com_error 를 던진다(기동 직후 0xc0000409).
		//   열린 직후 커서는 이미 첫 행이다. ADO 예외는 여기서 막아 코드표 없이라도 기동되게 한다.
		try {
		for(int nIdxForError = 0; nIdxForError < 100000; nIdxForError++)
		{
			CString strEQP_TYP, strERROR_CODE;
			CString strACTION_KOR, strACTION_ENG, strACTION_CHIN, strACTION_HUN;
			CString strMSG_KOR, strMSG_ENG, strMSG_CHIN, strMSG_HUN;
			strEQP_TYP = pRswError->GetItem(_T("EQP_TYP"));
			if (strEQP_TYP.IsEmpty()) break;	// EOF (COALESCE 라 데이터가 있으면 빈 값이 아니다)
			if (nRowCnt > 0 && nIdxForError >= nRowCnt) break;	// 행 수를 알면 그만큼만 (커서 끝 넘어 읽지 않게)
			CString strCodeTmp = pRswError->GetItem(_T("EQP_ERR_CD"));
			strERROR_CODE.Format(_T("%04s"), (LPCTSTR)strCodeTmp);
			CEQP_ECD_MST* pMapItem = new CEQP_ECD_MST(strEQP_TYP, strERROR_CODE);
			strACTION_KOR = pRswError->GetItem(_T("ACTION_KOR"));
			strACTION_ENG = pRswError->GetItem(_T("ACTION_ENG"));
			strACTION_CHIN = pRswError->GetItem(_T("ACTION_CHIN"));
			strACTION_HUN = pRswError->GetItem(_T("ACTION_HUN"));
			strMSG_KOR = pRswError->GetItem(_T("MSG_KOR"));
			strMSG_ENG = pRswError->GetItem(_T("MSG_ENG"));
			strMSG_CHIN = pRswError->GetItem(_T("MSG_CHIN"));
			strMSG_HUN = pRswError->GetItem(_T("MSG_HUN"));
			pMapItem->SetValues_ACTION(strACTION_KOR, strACTION_ENG, strACTION_CHIN, strACTION_HUN);
			pMapItem->SetValues_MSG(strMSG_KOR, strMSG_ENG, strMSG_CHIN, strMSG_HUN);
			m_pErrorMst->m_Map->SetAt(pMapItem->GetTupleKeyEQP_ECD_MST(), pMapItem);
			nLoaded++;
			if (nRowCnt > 0 && nLoaded >= nRowCnt) break;
			if (!pRswError->MoveNext()) break;
		}
		}
		catch (_com_error& e) { strMessage.Format(_T("ADO %s"), (LPCTSTR)e.Description()); }
		catch (...) { strMessage = _T("exception"); }
	}
	CLib::UiLog(_T("[ERRMST] EQP_ECD_MST %d건 적재 (RecordCount=%d)%s"), nLoaded, nRowCnt,
		strMessage.IsEmpty() ? _T("") : (LPCTSTR)(_T(" ERR ") + strMessage));
	delete pRswError;	// [LGLS 2026-09-10] 누수(기동 시 1회)
}


CString CEcsDoc::GetQrySelectFIRE()
{
	CString CRLF = _T("\r\n");
	CString strSql = _T("");

	strSql += CRLF + _T("SELECT CM.WH_TYP AS WH_TYP ");
	strSql += CRLF + _T("	   ,") + NVL + _T("(CCD_WH_TYP.CCD_NM_KOR,'30') AS WH_TYP_NM ");
	strSql += CRLF + _T("	   ,'0' AS PLC_NO ");
	strSql += CRLF + _T("	   ,") + NVL + _T("(CCD_EQP_NO.CCD_NM_KOR,'0') AS EQP_NO ");
	strSql += CRLF + _T("	   ,") + NVL + _T("(CM.CELL_NO,'00-000-00') AS CELL_NO ");
	strSql += CRLF + _T("	   ,") + NVL + _T("(CCD_FIRE.CCD_NM_KOR,'N') AS FIRE_OD_RQ_YN ");
	strSql += CRLF + _T("  FROM CELL_MST CM");
	strSql += CRLF + _T("					 LEFT OUTER JOIN COMMON_CODE CCD_WH_TYP ");
	strSql += CRLF + _T("					         ON CCD_WH_TYP.CDX_CD = 'WH_TYP' ");
	strSql += CRLF + _T("					        AND CCD_WH_TYP.CCD_CD = CM.WH_TYP ");
	strSql += CRLF + _T("					        AND CCD_WH_TYP.WH_TYP LIKE ") + CLib::QuotLikeLR(m_WH_TYP);
	strSql += CRLF + _T("					 LEFT OUTER JOIN COMMON_CODE CCD_EQP_NO ");
	strSql += CRLF + _T("					         ON CCD_EQP_NO.CDX_CD = 'SC_NO' ");
	strSql += CRLF + _T("					        AND CCD_EQP_NO.CCD_CD = CM.CELL_SC_NO ");
	strSql += CRLF + _T("					        AND CCD_EQP_NO.WH_TYP LIKE ") + CLib::QuotLikeLR(m_WH_TYP);
	strSql += CRLF + _T("					 LEFT OUTER JOIN COMMON_CODE CCD_FIRE ");
	strSql += CRLF + _T("					         ON CCD_FIRE.CDX_CD = 'FIRE_OD_RQ_YN' ");
	strSql += CRLF + _T("					        AND CCD_FIRE.CCD_CD = CM.FIRE_OD_RQ_YN ");
	strSql += CRLF + _T("					        AND CCD_FIRE.WH_TYP LIKE ") + CLib::QuotLikeLR(m_WH_TYP);
	strSql += CRLF + _T(" WHERE CM.FIRE_OD_RQ_YN = 'Y' ");
	
	
	return CLib::GetCommonCodeLang(strSql, (int)m_enLang);
}

CFireParms* CEcsDoc::CreateFireParm(CRecordSetWrap* pRsw)
{
	CFireParms* pParm = new CFireParms();
	CString strWH_TYP = pRsw->GetItem(_T("WH_TYP"));
	CString strWH_TYP_NM = pRsw->GetItem(_T("WH_TYP_NM"));
	CString strPLC_NO = pRsw->GetItem(_T("PLC_NO"));
	CString strEQP_NO = pRsw->GetItem(_T("EQP_NO"));
	CString strCELL_NO = pRsw->GetItem(_T("CELL_NO"));
	pParm->SetSTR(strWH_TYP, strWH_TYP_NM, strPLC_NO, strEQP_NO, strCELL_NO, _T(" "), _T("100"), (int)m_enLang);
	if(pParm->InitializeThis() == FALSE)
	{
		return NULL;
	}
	return pParm;
}

int CEcsDoc::GetFireMessage()
{
	if (m_pErrorMst == NULL) m_pErrorMst = new CErrorMst(this);	// [LGLS 2026-09-21] 적재된 코드표를 빈 것으로 덮지 않게
	//if(m_pUrmDB == NULL){ return -1; };
	
	CString strSql;
	int nRowCnt = 0;
	CString strMessage = _T("");

	strSql.Format(_T("SELECT ") + NVL + _T("(FIRE_OD_RQ_YN,'N') AS FIRE_OD_RQ_YN \n")
			  _T("  FROM CELL_MST \n")
			  _T(" WHERE FIRE_OD_RQ_YN = 'N' \n"));
	
	_RecordsetPtr rtrsPtr = GetSelectQryRecordsetPtr(strSql, nRowCnt, strMessage);
	CRecordSetWrap* pRsw = new CRecordSetWrap(rtrsPtr);
	delete pRsw;

	return nRowCnt;
}

int CEcsDoc::GetSelectQryCnt(CString pStrSql)
{
	if(IsConnectDB(m_pUrmDBAccess) == FALSE){ return FALSE; };
	return m_pUrmDBAccess->SelectQryCnt(pStrSql);
}

int CEcsDoc::GetSelectQryCnt_DLG(CString pStrSql)
{
	if(IsConnectDB(m_pDlgUrmDBAccess) == FALSE){ return FALSE; };
	return m_pDlgUrmDBAccess->SelectQryCnt(pStrSql);
}

int CEcsDoc::ExcuteQueryString_DLG( CString pstrSql )
{
	if(IsConnectDB(m_pDlgUrmDBAccess) == FALSE){ return FALSE; };
	return m_pDlgUrmDBAccess->m_pAdoDB->ExecuteQueryString(pstrSql);
}

int CEcsDoc::ExcuteQueryString( CString pstrSql )
{
	if(IsConnectDB(m_pUrmDBAccess) == FALSE){ return FALSE; };
	return m_pUrmDBAccess->m_pAdoDB->ExecuteQueryString(pstrSql);
}

long CEcsDoc::BeginTrans()
{
	return 1;
}


long CEcsDoc::RollbackTrans()
{
	return 1;
}


// [LGLS 2026-08-31] ★ADO 트랜잭션 호출을 예외로부터 보호한다★
//   ADO 의 BeginTrans/CommitTrans/RollbackTrans 는 실패하면 _com_error 를 ★던진다★.
//   그 예외가 MFC 메시지 핸들러 밖으로 나가면 terminate() → abort() 로 ★프로세스가 죽는다.★
//   실측 : 반자동 TEST(700ms 타이머)의 InsertJob → CommitTrans_DLG 에서 _com_error 가 나와
//          Ecs.exe 가 "Debug Error! abort() has been called" 로 정지했다.
//          (크래시 리포트 Ecs20260831_154833.RPT : _Connection15::CommitTrans → _com_raise_error)
//   m_bTrans 는 문서 단위 공유 플래그라, 연결이 끊기거나 서버 측에서 트랜잭션이 이미 끝나면
//   플래그만 true 로 남아 다음 Commit 이 예외를 던진다. 예외를 삼키고 플래그를 정리한 뒤
//   호출부가 반환값만 보면 되게 한다.
long CEcsDoc::BeginTrans_DLG()
{
	if(IsConnectDB(m_pDlgUrmDBAccess) == FALSE){ return FALSE; };
	
	if (m_bTrans == false)
	{
		try
		{
			m_pDlgUrmDBAccess->m_pAdoDB->BeginTrans();
			m_bTrans = true;
		}
		catch (_com_error&) { m_bTrans = false; return 0; }
		catch (...)         { m_bTrans = false; return 0; }
	}
	

	return 1;
}

long CEcsDoc::RollbackTrans_DLG()
{
	if(IsConnectDB(m_pDlgUrmDBAccess) == FALSE){ return FALSE; };
	
	if (m_bTrans == true)
	{
		try { m_pDlgUrmDBAccess->m_pAdoDB->RollbackTrans(); }
		catch (_com_error&) { }   // 실패해도 아래에서 m_bTrans 를 내린다 - 남으면 다음 Commit 이 또 던진다
		catch (...)         { }
	}
	
	m_bTrans = false;

	return 1;
}

long CEcsDoc::CommitTrans_DLG()
{	
	if(IsConnectDB(m_pDlgUrmDBAccess) == FALSE){ return FALSE; };

	if (m_bTrans == true)
	{
		try { m_pDlgUrmDBAccess->m_pAdoDB->CommitTrans(); }
		catch (_com_error&) { m_bTrans = false; return 0; }
		catch (...)         { m_bTrans = false; return 0; }
	}
	
	m_bTrans = false;

	return 1;
}

long CEcsDoc::CommitTrans()
{
	return 1;
}

BOOL CEcsDoc::Permission(CString pWID_ID, int pEN_PERM)
{
	// [LGLS] (버그 수정) 기존: new CPermission() 누수 + 룩업 성공 시 dangling 포인터 참조.
	//        룩업 실패(권한 미정의 화면)는 허용으로 처리해 기존 기본 동작을 유지한다.
	CPermission* pPermission = NULL;
	if (m_pUserInfo.Lookup(pWID_ID, pPermission) == FALSE || pPermission == NULL)
	{
		return TRUE;
	}

	if (pEN_PERM < 0 || pEN_PERM >= 8)
	{
		return FALSE;
	}

	return pPermission->m_ArrPerm[pEN_PERM];
}

BOOL CEcsDoc::GetQueryInsertClientLog(CString pWIN_ID, CString pLUGG_NO, CString pBOTTOM_TRAY, CString pTOP_TRAY, CString pMESSAGE, BOOL bAlarm /* = FALSE */)
{
	CString CRLF = _T("\r\n");
	CString strSql = _T("");
	
	strSql += CRLF + _T("			INSERT INTO WCS_CLIENT_LOG			");
	strSql += CRLF + _T("				( WH_TYP  						");
	strSql += CRLF + _T("				, INS_DT  						");
	strSql += CRLF + _T("				, IP      						");
	strSql += CRLF + _T("				, USER_ID 						");
	strSql += CRLF + _T("				, WIN_ID  						");
	strSql += CRLF + _T("				, LUGG_NO 						");
	strSql += CRLF + _T("				, BOTTOM_TRAY  					");
	strSql += CRLF + _T("				, TOP_TRAY  					");
	strSql += CRLF + _T("				, MESSAGE 						");
	strSql += CRLF + _T("				, ALARM_YN )					");
	strSql += CRLF + _T("				VALUES 							");
	strSql += CRLF + _T("				( '") + m_WH_TYP + _T("' 		");
	strSql += CRLF + _T("				, ")  + SYSDATE + _T("			");
	strSql += CRLF + _T("				, '") + m_PC_IP + _T("'			");
	strSql += CRLF + _T("				, '") + m_strId + _T("'			");
	strSql += CRLF + _T("				, '") + pWIN_ID + _T("'			");
	strSql += CRLF + _T("				, '") + pLUGG_NO + _T("'		");
	strSql += CRLF + _T("				, '") + pBOTTOM_TRAY + _T("'	");
	strSql += CRLF + _T("				, '") + pTOP_TRAY + _T("'		");
	// [LGLS 2026-09-17] MESSAGE column is varchar(200): trim so INSERT never fails on long (Korean, 2-byte) text. (user report: two popups)
	{
		int nBytes = ::WideCharToMultiByte(949, 0, pMESSAGE, -1, NULL, 0, NULL, NULL) - 1;
		while (nBytes > 196 && pMESSAGE.GetLength() > 0)
		{
			pMESSAGE = pMESSAGE.Left(pMESSAGE.GetLength() - 1);
			nBytes = ::WideCharToMultiByte(949, 0, pMESSAGE, -1, NULL, 0, NULL, NULL) - 1;
		}
		pMESSAGE.Replace(_T("'"), _T("''"));
	}
	strSql += CRLF + _T("				, '") + pMESSAGE + _T("'			");
	strSql += CRLF + _T("				, '") + CString(bAlarm ? _T("Y") : _T("N")) + _T("')	");

 	BOOL isSuccess = ExcuteQueryString_DLG(strSql);
	if(isSuccess == FALSE)
	{
		// [LGLS 2026-09-17] no popup for a failed audit-log insert - it doubled the message box on manual direction change (user report).
		TRACE(_T("CLIENT LOG insert failed"));
	}
	// [LGLS 2026-08-22] 구 CLog::Write 의 bAlarm 처리(PumpupAlarm) 대응 -
	//   로그를 남기면서 이 PC 의 경고창에 즉시 띄운다. 다른 Client 는 ALARM_YN 을
	//   보고 자기 주기에 가져간다.
	if (bAlarm && m_pWarningDlg != NULL && ::IsWindow(m_pWarningDlg->GetSafeHwnd()))
	{
		((CWarningDlg*)m_pWarningDlg)->PumpupAlarm(pWIN_ID, pLUGG_NO, pMESSAGE);
	}
	
	return isSuccess;	

}

void CEcsDoc::SetMsgLangDef()
{
	TCHAR chrFileName[500];
	GetModuleFileName(NULL, chrFileName, MAX_PATH);
	CString strAppPath = _T("");
	CString strCnt = _T("");
	CString strFor = _T("");
	int nCnt = 0;
	int iFor = 0;
	strAppPath.Format(_T("%s"),chrFileName);
	CString strExtension = _T(".ini");
	CString strFullPath = Global.GetConcatPath(strAppPath.Left(strAppPath.ReverseFind('\\')) + _T("\\rc_resource\\msg_box\\"), _T("msg_box"), strExtension);
	TCHAR szTemp[_MAX_PATH] = {0};
	::GetPrivateProfileString(_T("CNT"), _T("CNT"), _T("0"), szTemp, _MAX_PATH, strFullPath);
	strCnt.Format(_T("%s"), szTemp); 
	nCnt = CConvert::ToInt(strCnt);

	CString strKey, strLang = _T("");
	int nFind = 0;

	for (iFor = 1; iFor <= nCnt; iFor++)
	{
		strFor = CConvert::ToString(iFor);
		CString strValue = CLib::GetIniStringFromPath(strFullPath, strFor, (int)m_enLang);
		nFind = strValue.Find(_T("$"));
		strKey = strValue.Left(nFind);
		strLang = strValue.Right(strValue.GetLength() - nFind -1);

		CMsgBoxLang* pMsgBoxLang = new CMsgBoxLang();

		m_pMsgBoxLang.SetAt(strKey, pMsgBoxLang);

		if (m_enLang == EN_MSG_LANG::kor) {pMsgBoxLang->m_ArrPerm[EN_MSG_LANG::kor] = strLang;}
		else if (m_enLang == EN_MSG_LANG::chin) {pMsgBoxLang->m_ArrPerm[EN_MSG_LANG::chin] = strLang;}

	}
}

CString CEcsDoc::GetMsgLangDef(CString pKey)
{
	CMsgBoxLang* pMsgBoxLang = new CMsgBoxLang();

	m_pMsgBoxLang.Lookup(pKey , pMsgBoxLang);
	CString strReturn = pMsgBoxLang->m_ArrPerm[m_enLang];

	if (strReturn == _T("")) {strReturn = pKey;}

	if (pMsgBoxLang != NULL) {delete pMsgBoxLang;};

	return strReturn;
}

BOOL CEcsDoc::IsFireDlg()
{
	if(m_pFireMessageDlg == NULL){ return FALSE;};
	return TRUE;
}

void CEcsDoc::CreateFireMessageDlg()
{
	m_pFireMessageDlg = new CFireMessageDlg(this);
	m_pFireMessageDlg->Create(IDD_FIRE_MESSAGE);
}

void CEcsDoc::OnCreateScManualRet(CString pScNo)
{
	if (m_pScManualRet == NULL)
	{
		m_pScManualRet = new CScManualRet(this);
		this->m_pScManualRet->Create(IDD_SC_MANUAL_RET);
		CRect MainRect;
		CRect Rect;
		CRect PosRect;
		::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);   
		this->m_pScManualRet->GetWindowRect(&Rect); 

		PosRect.left = ((MainRect.right  - MainRect.left) - Rect.Width())  / 2; 
		PosRect.top  = ((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2; 
		this->m_pScManualRet->SetWindowPos(&m_pScManualRet->wndTop, PosRect.left, PosRect.top, 
			Rect.Width(), Rect.Height(), 
			SWP_SHOWWINDOW);

	}
	CSC_DATA* pSC_DATA = GetSC_DATA(pScNo);
	m_pScManualRet->m_pSC_DATA = pSC_DATA;
	m_pScManualRet->m_strScNo = pScNo;
	::SetWindowPos(m_pScManualRet->m_hWnd, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
	::SetWindowPos(m_pScManualRet->m_hWnd, HWND_NOTOPMOST, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE);
	ShowWindow(m_pScManualRet->m_hWnd, SW_SHOW);
}

BOOL CEcsDoc::EquipStatusCheck()
{
	CConnectStatus* pConnectStatus = new CConnectStatus(this);
	m_pConnectStatus = pConnectStatus;

	pConnectStatus->m_WH_TYP = m_WH_TYP;

	//HOST 통신 상태 확인 준비 완료
	m_blConnectStatus = TRUE;
	return TRUE;
}

// [LGLS 2026-07-20 재적용] 트랙 표시 모드 전환 (작업번호/트랙번호/제품정보)
void CEcsDoc::OnCommandTrackTextMode(UINT nID)
{
	// [LGLS 2026-08-22] 종전에는 (nID - ID_MONITORING_VIEW_JOBNO) 를 그대로 썼다.
	//   그 값은 작업번호=0 / 트랙번호=1 인데, 그리는 쪽(CTrackInfo::ApplyTrackTextMode)의 규약은
	//   1=작업번호 / 0=트랙번호 라 두 버튼이 서로 뒤바뀌어 동작했다. 규약에 맞춰 명시적으로 사상한다.
	switch (nID)
	{
	case ID_MONITORING_VIEW_JOBNO:    m_nTrackTextMode = 1; break;	// 작업번호
	case ID_MONITORING_VIEW_TRACKNO:  m_nTrackTextMode = 0; break;	// 트랙번호
	case ID_MONITORING_VIEW_PRODINFO: m_nTrackTextMode = 2; break;	// 적재용기 끝 4자리 (2026-09-17, 종전 제품정보)
	default: return;
	}
	m_dwAliveJobTick = 0;			// 보기를 바꾸면 작업번호 캐시를 즉시 갱신
	UpdateAllViews(NULL);
}

// [LGLS 2026-08-22] 지금 어떤 보기가 선택돼 있는지 리본 버튼에 표시한다.
void CEcsDoc::OnUpdateTrackTextMode(CCmdUI* pCmdUI)
{
	if (pCmdUI == NULL) return;
	int nWant = (pCmdUI->m_nID == ID_MONITORING_VIEW_JOBNO)   ? 1
			  : (pCmdUI->m_nID == ID_MONITORING_VIEW_TRACKNO) ? 0 : 2;
	pCmdUI->Enable(TRUE);
	pCmdUI->SetCheck((m_nTrackTextMode == nWant) ? 1 : 0);
}

// [LGLS 2026-08-22] 그 작업번호가 작업정보(JOB_MST)에 실재하는지.
//   트랙마다 조회하면 폴링 부담이 크므로 전체 작업번호를 2초에 한 번만 읽어 캐시한다.
// [LGLS 2026-08-22] 그 호기(S/C 901~905, RGV 801)에 물려 있는 진행 중 작업번호.
//   설비 데이터(SC_DATA_LGLS)만으로는 표시가 끊긴다 :
//     - 지시 전(작업 '20')       : 관측·지시값 모두 비어 있다
//     - 지시 직후               : 작업색만 켜지고 작업번호는 설비 반영 뒤에야 채워진다
//     - 완료 후                 : 지시값(PALLET_ID_OD)이 이전 작업 번호로 남는다
//   그래서 작업정보에서 직접 가져온다. 진행 중(20/21/25)인 작업의 호기를 보고 맞춘다.
//   입고는 도착지(DEST_POS), 출고는 출발지(START_POS)가 그 호기다.
//   IsJobInJobMst 와 같은 2초 캐시를 쓴다.
// [LGLS 2026-09-29] 출발지/도착지 이름표 캐시 (DEST_POS_DEF.REMARKS). 10초.
void CEcsDoc::RefreshPosDefCache()
{
	DWORD dwNow = ::GetTickCount();
	if (m_dwPosDefTick != 0 && dwNow - m_dwPosDefTick < 10000) return;
	m_dwPosDefTick = dwNow;

	CString strSql;
	strSql.Format(_T(" SELECT MC_NO, ") + NVL + _T("(REMARKS,'') AS REMARKS ")
				  _T("   FROM DEST_POS_DEF WHERE WH_TYP = '%s' "), (LPCTSTR)m_WH_TYP);
	int nRowCnt = 0; CString strMsg;
	_RecordsetPtr pRs = GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMsg);
	if (nRowCnt <= 0) return;

	m_mapPosDef.RemoveAll();
	CRecordSetWrap* pRsw = new CRecordSetWrap(pRs);
	pRsw->MoveFirst();
	for (int i = 0; i < nRowCnt; i++)
	{
		CString strMc = pRsw->GetItem(_T("MC_NO"));   strMc.Trim();
		CString strRm = pRsw->GetItem(_T("REMARKS")); strRm.Trim();
		if (!strMc.IsEmpty()) m_mapPosDef.SetAt(strMc, strRm);
		pRsw->MoveNext();
	}
	delete pRsw;
}

// [LGLS 2026-09-29] 출발지/도착지 한 칸 표기 (사용자 지시).
//   REMARKS 가 "IMS101 C/V#11 입출고대 TR#22" 면 → 입출고대[101] TR#22
//   REMARKS 가 "S/C#1"                        면 → S/C #1호기[901]
//     bWithLoc(작업 판넬)이면 크레인은 S/C #1[00-000-00] 로 셀 위치를 넣는다.
//   이름표가 없으면 코드를 그대로 돌려준다 - 없는 정보를 지어내지 않는다.
CString CEcsDoc::PosLabel(LPCTSTR lpszCode, LPCTSTR lpszLoc, BOOL bWithLoc)
{
	CString strCode(lpszCode == NULL ? _T("") : lpszCode); strCode.Trim();
	CString strLoc (lpszLoc  == NULL ? _T("") : lpszLoc ); strLoc.Trim();
	if (strCode.IsEmpty()) return _T("");

	RefreshPosDefCache();
	CString strRm;
	if (!m_mapPosDef.Lookup(strCode, strRm) || strRm.IsEmpty())
		return strCode;				// 이름표가 없다 - 코드 그대로

	// ── 크레인 : "S/C#1" ─────────────────────────────────────────
	if (strRm.Find(_T("S/C")) == 0)
	{
		CString strNo;
		int nSharp = strRm.Find(_T('#'));
		if (nSharp >= 0) strNo = strRm.Mid(nSharp + 1);
		strNo.Trim();

		CString strOut;
		if (bWithLoc)
			strOut.Format(_T("S/C #%s[%s]"), (LPCTSTR)strNo,
						  strLoc.IsEmpty() ? (LPCTSTR)strCode : (LPCTSTR)strLoc);
		else
			strOut.Format(_T("S/C #%s호기[%s]"), (LPCTSTR)strNo, (LPCTSTR)strCode);
		return strOut;
	}

	// ── 작업대 : "IMS101 C/V#11 입출고대 TR#22" ──────────────────
	//   토큰으로 잘라 IMS·C/V·TR 을 걷어내면 남는 것이 작업대명이다.
	CString strIms, strTr, strName;
	{
		CString strWork = strRm;
		int nPos = 0;
		while (TRUE)
		{
			CString strTok = strWork.Tokenize(_T(" \t"), nPos);
			if (strTok.IsEmpty()) break;

			if (strTok.Find(_T("IMS")) == 0)      strIms = strTok.Mid(3);
			else if (strTok.Find(_T("TR#")) == 0) strTr  = strTok.Mid(3);
			else if (strTok.Find(_T("C/V")) == 0) { /* 설비 이름은 쓰지 않는다 */ }
			else
			{
				if (!strName.IsEmpty()) strName += _T(" ");
				strName += strTok;
			}
		}
	}
	strIms.Trim(); strTr.Trim(); strName.Trim();

	// [LGLS 2026-09-30] 작업대 명칭은 EcsDefine.xml 것을 쓴다 (사용자 지시).
	//   현장에서 이름을 바꾸고 싶으면 그 파일만 고치면 된다.
	//   찾는 키는 ★트랙번호★ 다 - 여기 strCode 가 DEST_POS_DEF.MC_NO 이고
	//   그 값이 곧 트랙번호라 EcsDefine.xml 의 Track number 와 바로 맞는다.
	//   IMS 번호와 트랙번호 표시는 종전대로 REMARKS 에서 온다 - 이름만 바꾼다.
	//   그 파일에 없는 트랙이면 종전대로 REMARKS 의 이름을 쓴다.
	{
		CString strXmlName;
		if (m_mapStationName.Lookup(strCode, strXmlName) && !strXmlName.IsEmpty())
			strName = strXmlName;
	}

	// 트랙번호는 2자리로 (Ecs.ini [MENU] TRACK_NO_DIGITS 와 같은 규칙)
	if (strTr.GetLength() > 2) strTr = strTr.Right(2);

	if (strName.IsEmpty()) return strCode;	// 풀 수 없으면 코드 그대로

	CString strOut = strName;
	if (!strIms.IsEmpty()) { CString t; t.Format(_T("[%s]"), (LPCTSTR)strIms); strOut += t; }
	if (!strTr.IsEmpty())  { CString t; t.Format(_T(" TR#%s"), (LPCTSTR)strTr); strOut += t; }
	return strOut;
}

CString CEcsDoc::GetVehicleJobNo(LPCTSTR lpszVehNo)
{
	CSingleLock _lockJob(&m_csJobCache, TRUE);
	CString strVeh(lpszVehNo == NULL ? _T("") : lpszVehNo);
	strVeh.Trim();
	if (strVeh.IsEmpty()) return _T("");

	RefreshJobCache();

	CString strJob;
	if (!m_mapVehJob.Lookup(strVeh, strJob)) return _T("");
	int nBar = strJob.Find(_T('|'));
	return (nBar >= 0) ? strJob.Left(nBar) : strJob;
}

// [LGLS 2026-08-23] 그 호기가 물고 있는 진행 중 작업의 구분(JOB_TYP). 없으면 빈 문자열.
//   설비 데이터에 작업번호가 아직 실리지 않은 구간에도 작업색을 내기 위해 쓴다.
// [LGLS 2026-08-23] 작업번호로 그 작업의 구분(1 입고 / 2 출고)을 얻는다.
//   RGV 는 호기별 작업 맵의 키(901~905)가 없으므로 자기가 실은 작업번호로 찾는다.
CString CEcsDoc::GetJobTypOfLugg(LPCTSTR lpszLugg)
{
	CSingleLock _lockJob(&m_csJobCache, TRUE);
	CString strLugg(lpszLugg == NULL ? _T("") : lpszLugg);
	strLugg.Trim();
	if (strLugg.IsEmpty() || strLugg == _T("0") || strLugg == _T("0000")) return _T("");

	RefreshJobCache();

	CString strTyp;
	if (m_mapAliveJob.Lookup(strLugg, strTyp)) return strTyp;
	return _T("");
}

CString CEcsDoc::GetVehicleJobTyp(LPCTSTR lpszVehNo)
{
	CSingleLock _lockJob(&m_csJobCache, TRUE);
	CString strVeh(lpszVehNo == NULL ? _T("") : lpszVehNo);
	strVeh.Trim();
	if (strVeh.IsEmpty()) return _T("");

	RefreshJobCache();

	CString strJob;
	if (!m_mapVehJob.Lookup(strVeh, strJob)) return _T("");
	int nBar = strJob.Find(_T('|'));
	return (nBar >= 0) ? strJob.Mid(nBar + 1) : _T("");
}

// [LGLS 2026-09-14] 그 호기에 물린 작업의 상태(크레인 25/29, RTV 35). 없으면 빈 문자열.
CString CEcsDoc::GetVehicleJobSta(LPCTSTR lpszVehNo)
{
	CSingleLock _lockJob(&m_csJobCache, TRUE);
	CString strVeh(lpszVehNo == NULL ? _T("") : lpszVehNo);
	strVeh.Trim();
	if (strVeh.IsEmpty()) return _T("");
	RefreshJobCache();
	CString strSta;
	if (!m_mapVehSta.Lookup(strVeh, strSta)) return _T("");
	return strSta;
}

// [LGLS 2026-09-14] 그 화물번호가 올라가 있는 C/V 트랙 목록 (예 "00104,00103,"). 없으면 빈 문자열.
CString CEcsDoc::GetTracksWithLugg(const CString& strLuggIn)
{
	CString strOut;
	CString strLugg(strLuggIn);
	strLugg.Trim();
	if (strLugg.IsEmpty() || strLugg == _T("0") || strLugg == _T("0000")) return strOut;
	CSingleLock _lockEqp(&m_csEqpData, TRUE);
	CString strKey;
	CEquipment* pEqp = NULL;
	for (POSITION pPos = m_MapEqps.GetStartPosition(); pPos != NULL; )
	{
		m_MapEqps.GetNextAssoc(pPos, strKey, pEqp);
		if (pEqp == NULL || pEqp->m_enKind != CEquipment::enCV) continue;
		CCv* pCv = (CCv*)pEqp;
		if (pCv->m_pInfo == NULL) continue;
		CString strTrk;
		CTrackInfo* pTrk = NULL;
		for (POSITION pT = pCv->m_pInfo->m_MapTrackInfo.GetStartPosition(); pT != NULL; )
		{
			pCv->m_pInfo->m_MapTrackInfo.GetNextAssoc(pT, strTrk, pTrk);
			if (pTrk == NULL || pTrk->m_pCV_DATA == NULL) continue;
			CString strOn = pTrk->m_pCV_DATA->V_LUGG_NO_RD;
			strOn.Trim();
			if (strOn == strLugg) strOut += strTrk + _T(",");
		}
	}
	return strOut;
}

// [LGLS 2026-09-14] VEH_CLEAR_MODE=3 판정 (사용자 지시 : 색이 뜨는 시점은 종전대로, 지우는 시점만 새 트랙 기록으로).
//   [LGLS 2026-09-19] 모드 3 으로 확정 - 키 삭제, 모드 2 전용 IsLuggOnCvTrack 삭제.
//   호기가 그 화물의 작업을 처음 물었을 때 화물이 있던 트랙 목록을 기억해 두고,
//   그 목록에 없는 트랙에 화물번호가 기록되면 "내려놓았다"로 본다.
//   - 출고 크레인 : 시작 때 트랙 없음(랙) -> H/S 트랙에 기록되는 순간 지운다
//   - 입고 크레인 : 시작 때 입고 트랙에 있음 -> 픽업 전에도 색이 남고(2 와 다른 점), 랙 하역은 29 로 지운다
//   - RTV        : 시작 때 픽업 트랙에 있음 -> 착지 트랙에 기록되는 순간 지운다 (픽업·착지 트랙에 잠깐 함께 있어도 됨)
BOOL CEcsDoc::IsLuggOnNewTrack(LPCTSTR lpszVehNo, const CString& strLuggIn)
{
	CString strVeh(lpszVehNo == NULL ? _T("") : lpszVehNo);
	strVeh.Trim();
	CString strLugg(strLuggIn);
	strLugg.Trim();
	if (strVeh.IsEmpty() || strLugg.IsEmpty() || strLugg == _T("0") || strLugg == _T("0000")) return FALSE;
	CString strNow = GetTracksWithLugg(strLugg);
	CSingleLock _lockJob(&m_csJobCache, TRUE);
	CString strSaved;
	if (!m_mapVehClear3.Lookup(strVeh, strSaved) || strSaved.Left(strLugg.GetLength() + 1) != strLugg + _T("|"))
	{
		m_mapVehClear3.SetAt(strVeh, strLugg + _T("|") + strNow);	// 이 작업을 처음 본다 - 시작 때 트랙 목록 기억
		return FALSE;
	}
	CString strStart = strSaved.Mid(strLugg.GetLength() + 1);
	int nPos = 0;
	CString strTok = strNow.Tokenize(_T(","), nPos);
	while (!strTok.IsEmpty())
	{
		if (strStart.Find(strTok + _T(",")) < 0) return TRUE;	// 시작 때 없던 트랙에 올라갔다 = 내려놓았다
		strTok = strNow.Tokenize(_T(","), nPos);
	}
	return FALSE;
}

// [LGLS 2026-08-23] 작업정보 캐시 갱신(2초). 종전에는 IsJobInJobMst 안에만 있었고
//   호기별 조회가 IsJobInJobMst(_T("0")) 로 갱신을 유도했는데, 그 함수는 "0" 이면
//   맨 앞에서 그냥 FALSE 를 돌려주므로 캐시가 영영 채워지지 않았다.
//   (그 탓에 크레인이 작업을 물고 있어도 색·작업번호가 비어 보였다)
void CEcsDoc::RefreshJobCache()
{
	// [LGLS 2026-09-09] 설비 스레드가 저마다 부른다. 락 없이는 한 스레드의 RemoveAll 과
	//   다른 스레드의 Lookup 이 겹쳐 해제된 CString 을 만진다(크래시).
	//   틱 검사도 락 안에서 해야 여러 스레드가 같은 순간에 DB 를 치지 않는다.
	CSingleLock _lockJob(&m_csJobCache, TRUE);
	if (m_dwAliveJobTick != 0 && (::GetTickCount() - m_dwAliveJobTick) < 2000) return;
	{
		m_dwAliveJobTick = ::GetTickCount();
		CString strSig;
		m_mapAliveJob.RemoveAll();
		m_mapVehJob.RemoveAll();
		m_mapVehSta.RemoveAll();	// [LGLS 2026-09-14]
		CString strSql;
		strSql.Format(_T(" SELECT LUGG_NO, ISNULL(JOB_TYP,'') AS JOB_TYP, ISNULL(START_POS,'') AS START_POS, ISNULL(DEST_POS,'') AS DEST_POS, ISNULL(JOB_STATUS,'') AS JOB_STATUS FROM JOB_MST WHERE WH_TYP = '%s' "), m_WH_TYP);
		int nRowCnt = 0;
		CString strMsg = _T("");
		_RecordsetPtr pRs = GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMsg);
		if (nRowCnt > 0)
		{
			CRecordSetWrap* pRsw = new CRecordSetWrap(pRs);
			pRsw->MoveFirst();
			for (int i = 0; i < nRowCnt; i++)
			{
				CString strItem = pRsw->GetItem(_T("LUGG_NO"));
				strItem.Trim();
				// 값에 작업구분을 담아 둔다(GetJobTypOfLugg 가 쓴다). 존재 판정은 Lookup 성공 여부로 한다.
				CString strTypCur = pRsw->GetItem(_T("JOB_TYP")); strTypCur.Trim();
				if (!strItem.IsEmpty()) m_mapAliveJob.SetAt(strItem, strTypCur);
				if (!strItem.IsEmpty()) strSig += strItem + _T(":") + strTypCur + _T(",");

				// [LGLS 2026-08-22] 진행 중(20/21/25) 작업은 그 호기에 물려 있는 것으로 본다.
				CString strSt = pRsw->GetItem(_T("JOB_STATUS")); strSt.Trim();
				strSig += strSt + _T(";");	// [LGLS 2026-09-14] 상태 전이도 다시 칠함 (VEH_CLEAR_MODE=3 고정)
				// [LGLS 2026-08-24] 20(구동대기)은 아직 크레인에 지시가 나가기 전이다.
				//   그때부터 표시하면 크레인에는 작업이 없는데 화면에만 번호가 뜬다
				//   (SC 상태창 작업번호는 비어 있는데 뷰에는 번호가 보이는 현상).
				//   실제로 크레인이 들고 있는 21(지시)/25(구동중)만 본다.
				// [LGLS 2026-08-31] ★29(크레인 완료)를 빠뜨려 색이 먼저 꺼졌다★ (사용자 지적)
				//   증상 : 출고를 마친 크레인에 작업번호만 남고 색이 없다.
				//   원인 : 21 은 구동지시 폐기(2026-08-30)로 더 이상 나오지 않고,
				//          신규 체계에서 크레인이 화물을 들고 있는 구간은 25(구동중)와 29(크레인 완료)다.
				//          29 를 안 보니 GetVehicleJobNo/JobTyp 가 빈 값이 되고,
				//          GetForkColor1 이 LIGHT_GRAY 로 빠져나갔다.
				//          반면 화면의 작업번호는 설비값(PALLET_ON_VEHICLE_RD)이라 남아 있었다.
				// [LGLS 2026-09-01] RGV 구간(35/39)은 RTV(801) 키로 캐시한다 - RtvInfo 의
				//   번호·색 단일 소스. 설비 차상 미러는 내려놓은 뒤에도 이전 번호를 들고 있어
				//   "색 없이 번호만"(9024) 잔상이 났다.
				// [LGLS 2026-09-08] ★39(RGV 반송 완료)는 빼다★ (사용자 지적)
				//   39 는 CompleteRGVReal 이 RtvResetComplete() 로 RTV 지시를 이미 지운 뒤다.
				//   RTV 는 손을 뗐는데 화면에는 번호와 색이 남아, 작업이 완전히 끝날 때까지
				//   RTV 가 그 작업을 들고 있는 것처럼 보였다. 반송 중(35)만 RTV 에 매단다.
				if (strSt == _T("35"))
				{
					if (!strItem.IsEmpty())
						{ m_mapVehJob.SetAt(_T("801"), strItem + _T("|") + strTypCur); m_mapVehSta.SetAt(_T("801"), strSt); }
				}
				if (strSt == _T("25") || strSt == _T("29"))
				{
					CString strTyp = strTypCur;
					CString strVeh = (strTyp == _T("2") || strTyp == _T("12"))
									 ? pRsw->GetItem(_T("START_POS")) : pRsw->GetItem(_T("DEST_POS"));
					strVeh.Trim();
					// 값은 "작업번호|작업구분" 으로 담는다(색 표시에 구분이 필요하다).
					if (!strVeh.IsEmpty() && !strItem.IsEmpty())
						{ m_mapVehJob.SetAt(strVeh, strItem + _T("|") + strTyp); m_mapVehSta.SetAt(strVeh, strSt); }
				}
				pRsw->MoveNext();
			}
			delete pRsw;
		}
		// [LGLS 2026-08-31] 작업정보가 바뀌었으면 버전을 올린다.
		//   설비 데이터가 그대로면 화면을 다시 그리지 않기 때문에(m_bModified 체크),
		//   작업이 삭제돼도 크레인/트랙에 번호가 그대로 남았다(9010 사례).
		if (strSig != m_strJobCacheSig)
		{
			m_strJobCacheSig = strSig;
			m_dwJobCacheVer++;
		}
	}
}

BOOL CEcsDoc::IsJobInJobMst(LPCTSTR lpszLugg)
{
	CSingleLock _lockJob(&m_csJobCache, TRUE);
	if (lpszLugg == NULL) return FALSE;
	CString strLugg(lpszLugg);
	strLugg.Trim();
	if (strLugg.IsEmpty() || strLugg == _T("0") || strLugg == _T("0000")) return FALSE;

	RefreshJobCache();


	CString strDummy;
	return m_mapAliveJob.Lookup(strLugg, strDummy);
}

// [LGLS 2026-08-13] 리본 MANUAL > 반자동 TEST : 반자동 TEST 창 열기 (모덜리스, 문서가 소유)
void CEcsDoc::OnCommandSemiTestOpen()
{
	if (m_pSemiTest != NULL && !::IsWindow(m_pSemiTest->m_hWnd))
	{
		delete m_pSemiTest;
		m_pSemiTest = NULL;
	}
	if (m_pSemiTest == NULL)
	{
		m_pSemiTest = new CSemiTestDlg(this);
		m_pSemiTest->Create(IDD_LGLS_SEMI_TEST);
		CRect MainRect;
		CRect Rect;
		::AfxGetApp()->GetMainWnd()->GetWindowRect(&MainRect);
		m_pSemiTest->GetWindowRect(&Rect);
		m_pSemiTest->SetWindowPos(&CWnd::wndTop,
			((MainRect.right  - MainRect.left) - Rect.Width())  / 2,
			((MainRect.bottom - MainRect.top)  - Rect.Height()) / 2,
			Rect.Width(), Rect.Height(), SWP_SHOWWINDOW);
	}
	m_pSemiTest->ShowWindow(SW_SHOW);
	m_pSemiTest->SetForegroundWindow();
}

// [LGLS 2026-08-13] 리본 MANUAL > TEST 초기화 :
//   CV/SC/RTV 설비 데이터의 작업 관련 값과 JOB_MST 작업정보를 모두 초기화한다. (반자동 TEST 클린 스타트용)
void CEcsDoc::OnCommandSemiTestClear()
{
	if (AfxMessageBox(GetMsgLangDef(_T("CV/SC/RTV 데이터와 모든 작업정보를 초기화하시겠습니까?")), MB_YESNO | MB_ICONWARNING) != IDYES)
		return;

	CStringArray arSql;
	arSql.Add(_T("DELETE FROM JOB_MST WHERE WH_TYP = '") + m_WH_TYP + _T("'"));
	arSql.Add(_T("UPDATE CV_DATA SET LUGG_NO_RD='0000', JOB_TYP_RD='0', DEST_POS_RD='000', ERROR_CODE='0' WHERE WH_TYP='") + m_WH_TYP + _T("'"));
	arSql.Add(_T("UPDATE SC_DATA_LGLS SET ITN_LUGG_FK1='0', ITN_LUGG_FK2='0', LUGG_NO_FK1_OD='0', JOB_TYP_OD='0', CMD_RQ_YN='N', HOST_SEND_YN='N', HOST_ERR_SEND_YN='N' WHERE WH_TYP='") + m_WH_TYP + _T("'"));
	arSql.Add(_T("UPDATE RTV_DATA_LGLS SET LUGG_OD='0', JOB_TYP_OD='0', CMD_RQ_YN='N' WHERE WH_TYP='") + m_WH_TYP + _T("'"));

	BeginTrans_DLG();
	for (int i = 0; i < arSql.GetSize(); i++)
	{
		if (!ExcuteQueryString_DLG(arSql[i]))
		{
			RollbackTrans_DLG();
			AfxMessageBox(GetMsgLangDef(_T("TEST 초기화 실패")));
			return;
		}
	}
	CommitTrans_DLG();
	AfxMessageBox(GetMsgLangDef(_T("TEST 초기화 완료")));
}

// ===================================================================
// [LGLS 2026-11-04] 리본 [수동조작]-[CV 지우기] (사용자 지시).
//   R 트래킹은 ASCII 라 ECS 가 '0' 을 써도 0x30 이 남아 PLC 는 값이 있다고 본다. 그래서 PLC 담당자가 M 영역 한 비트(7번째,
//   WCS_DB.INI [HMI_DELETE] CV_AREA/CV_ADDR)를 열어 주고, 그 비트가 1 이면 PLC 가 모든 C/V 의 R 영역을 0 으로 지운다.
//   ECS 는 CV_DATA 한 행(가장 작은 트랙)에 CMD_RQ_ID 'CVCLR' 를 남기고, 설비 통신(WCS_TASK_CV CvThread)이 그 비트에 1 을 쓴다.
//   끄는 것은 PLC 다. DB 열 추가 없음 - 기존 CMD_RQ_ID/CMD_RQ_YN 명령 통로를 그대로 쓴다.
// ===================================================================
void CEcsDoc::OnCommandCvClear()
{
	CString strAsk;
	strAsk.Format(_T("%s\n\n%s"),
		(LPCTSTR)GetMsgLangDef(_T("모든 C/V 의 트래킹(R 영역) 데이터를 지우도록 PLC 에 신호(M 비트 1)를 보내시겠습니까?")),
		(LPCTSTR)GetMsgLangDef(_T("설비 위 화물 정보가 모두 지워집니다. 반송 중인 화물이 없을 때만 누르십시오.")));
	if (AfxMessageBox(strAsk, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;

	CString strSql;
	strSql.Format(_T(" UPDATE CV_DATA SET CMD_RQ_ID = 'CVCLR', CMD_RQ_PARM = '', CMD_RQ_YN = 'Y', WRITE_UPD_DT = ") + SYSDATE +
		_T(" WHERE WH_TYP = '%s' AND MC_NO = (SELECT MIN(MC_NO) FROM CV_DATA WHERE WH_TYP = '%s') "),
		(LPCTSTR)m_WH_TYP, (LPCTSTR)m_WH_TYP);
	CString strLog = _T("CV 지우기 요청(CVCLR) - 설비 통신이 [HMI_DELETE] CV M 비트에 1 을 쓴다(R 트래킹 0 클리어는 PLC)");
	if (BeginTrans_DLG() < 1) { AfxMessageBox(GetMsgLangDef(_T("실패"))); return; }
	if (!GetQueryInsertClientLog(_T("CEcsDoc"), _T(""), _T(""), _T(""), strLog) || !ExcuteQueryString_DLG(strSql))
	{
		RollbackTrans_DLG();
		AfxMessageBox(GetMsgLangDef(_T("실패")));
		return;
	}
	CommitTrans_DLG();
	CLib::UiLog(_T("[CVCLR] request"));
	AfxMessageBox(GetMsgLangDef(_T("CV 지우기를 요청했습니다. 설비 통신이 PLC 에 기록합니다.")));
}
