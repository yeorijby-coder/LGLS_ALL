// Lib.h : Global Library Header

#pragma once

class CEcsDoc;
class CTrackInfo;
class CJobItem;
class CComboBoxWrapper;
class CAdoDB;
class CLib
{


public:
	static CString GetTupleKeyEQP_ECD_MST(CString pstrEQP_TYP, CString pstrERROR_CODE);
	// [LGLS 2026-09-17] 크레인 에러코드 판정 - Ecs.ini [SC_ERR] DUAL_CODES(기본 73,74) / EMPTY_CODES(기본 75)
	static BOOL IsScDualErr(CString strErr);
	static BOOL IsScEmptyErr(CString strErr);
	static BOOL IsCodeInList(CString strList, CString strErr);
	// [LGLS 2026-09-17] 에러코드 + 마스터 문구 ("0073 좌측 렉 이중입고"). 정상/빈 값은 그대로, 마스터에 없으면 코드만
	static CString ErrCodeText(CEcsDoc* pDoc, CString strEqpTyp, CString strErr);
	static CString ScErrTyp();
	// [LGLS 2026-09-21] 설비 대화상자 EDIT 흐름 표시 - 글자가 칸보다 길면 한 글자씩 왼쪽으로 흘린다 (사용자 지시)
	static void MarqueeTick(CWnd* pDlg);


public:
	static BOOL IsSet(BYTE Byte, int nPos);
	static BOOL IsSet(WORD Word, int nPos);
	static BOOL IsSet(DWORD dwWord, int nPos);
	static BOOL IsSet(UINT Int, int nPos);
	static void SetBit(WORD& wValue, int nPos, BOOL bSet);

	static int Power(int x, int y);

	static DWORD HexStrToDWORD(BYTE* bySrc);
	static WORD HexStrToWORD(BYTE* bySrc);
	static BYTE HexStrToBYTE(BYTE* bySrc);
	static BYTE HexStrToBYTE(BYTE bySrc);
	static char DecToChar(int nSrc);
	static int CharToDec(char szSrc);

	static BYTE GetByteL(WORD wValue) { return (BYTE)(wValue & 0x00FF); }
	static BYTE GetByteH(WORD wValue) { return (BYTE)((wValue & 0xFF00) >> 8); }
	static WORD GetWord(BYTE ucHigh, BYTE ucLow) { return (WORD)((ucHigh << 8) | ucLow); }

	static DWORD	SwapToDWord(BYTE *pSrc);
	static WORD		SwapToWord(BYTE *pSrc);

public:
	static CString ToString(int nValue);
	static CString ToString(UINT uValue);
	static CString Quot(CString strValue);
	static CString Concat(CString pstrValue1, CString pstrValue2);

public:
	static CString ConvertCTimeToOracleDateTimeString(CTime pDate, CTime pTime);
	static void ApplyTopN(CString& strSql, CString strN);	// [LGLS] insert TOP n after first SELECT (MSSQL paging)
	static CString ConvertCTimeToOracleTimeString(CTime t);
	static CString ConvertCTimeToOracleDateString(CTime t);
	static CString ConvertReasonToString(int nType);
	static CString ConvertScStationToImsScNo(CString strScStation);
	static CString ConvertImsScNoToScStation(CString strImsScNo);
	static CString ConvertEcsScNoToImsScNo(CString strEcsScNo);

public:
	static HICON HICONFromPATH(CString pstrPath);

public:
	static CString GetSystemErrMsg(int nErrNo=0);
	static CString GetExceptionString(CException* e);
	static CString GetHostResultSting(int nResultCode);

public:
	enum { enLengthIDPID = 11, enLengthBIDPID = 12, enLengthBarcode = 6 };
	static BOOL IsValidIDPID(CString& strIDPID);
	static BOOL IsValidBIDPID(CString& strBIDPID);
	static BOOL IsValidBarcode(CString& strBarcode);
	static BOOL IsValidLine(int nLine);
	static BOOL	IsDestStn2F(CString strDestStn); //조립동 2층으로 가는 작업인지를 체크

public:
	// [LGLS 2026-09-11] 차상에 화물이 있는가(구 ECS Vehicle.IsPalletExist 와 같은 뜻).
	//   원본 : SC_DATA_LGLS.SENSOR_FK_RD / RTV_DATA_LGLS.SENSOR_RTV_RD
	//          0 = 비었음, 1/2/3 = 적재(포크1 / 포크2 / 양쪽)
	//   값이 비어 있으면 TRUE 를 돌려준다 - 현장 PLC 가 이 비트를 안 채울 때
	//   표시가 통째로 사라지는 쪽이 더 나쁘다(판정하지 않고 종전 동작을 둔다).
	static BOOL IsVehicleLoaded(CString strSensor);
	// [LGLS 2026-09-29] 크레인 작업번호·색을 지시 시점부터 보일지 (사용자 지시).
	//   Ecs.ini [MENU] VEH_SHOW_ON_ORDER : 1(기본) 지시(25)부터 / 0 종전(화물을 실어야)
	static BOOL IniVehShowOnOrder();

	// [LGLS 2026-09-11] 대화상자 위치를 모니터 작업 영역 안으로 밀어 넣는다.
	//   종전 위치 식은 메인 창이 (0,0) 에 있다고 보고 폭·높이만 썼다. 배율이 걸린
	//   PC(이 프로그램은 DPI 비인식)에서는 앱이 보는 화면이 줄어 값이 음수가 되고,
	//   제목줄이 화면 위로 나가 창을 옮길 수도 없게 된다.
	static void ClampToWorkArea(CWnd* pRef, CRect& rcPos, int nWidth, int nHeight);

	// [LGLS 2026-09-11] 화면 조작 단계 기록 (LOG\ECS_UI_yyyymmdd.log).
	//   현장에서 "크레인을 눌렀는데 안 열리고 멈춘다" 가 어디서 멎는지 가리기 위한 것.
	//   모달은 띄우지 않는다 - 운전 중에 상자가 뜨면 그 자체로 화면이 멈춘다.
	//   Ecs.ini [MENU] UI_TRACE=0 이면 아무것도 쓰지 않는다(기본 1).
	static void UiLog(LPCTSTR lpszFmt, ...);
	// [LGLS 2026-09-11] 실행 환경을 한 번만 기록(DWM 합성 여부, 캡션/프레임 메트릭, OS).
	//   현장(Win7/2012)과 개발 PC(Win11)의 차이를 로그에서 바로 보기 위한 것.
	static void UiEnvLog();

	// [LGLS 2026-09-12] Ecs.ini 핫 리로드. 그리기마다 불리는 함수는 값을 캐시해 두는데,
	//   CEcsView 가 ini 저장을 감지하면 IniCacheReset() 으로 비워 다음 호출에 다시 읽게 한다(재기동 불필요).
	// [LGLS 2026-12-04] 모든 Client 가 같이 쓰는 설정 - DB 표 ECS_OPTION (사용자 지시).
	//   Ecs.ini 에 같은 키가 남아 있어도 읽지 않는다. DB 를 못 읽으면 마지막으로 읽은 값,
	//   한 번도 못 읽었으면 코드 기본값을 쓴다.
	static void    OptLoad(CAdoDB* pAdo);									// 표를 통째로 다시 읽는다
	static CString OptStr(LPCTSTR pszSection, LPCTSTR pszKey, LPCTSTR pszDef);
	static int     OptInt(LPCTSTR pszSection, LPCTSTR pszKey, int nDef);
	static long    OptVersion();											// 값이 바뀔 때마다 1 증가

	static void IniCacheReset();
	static int  IniUiTrace();		// [MENU] UI_TRACE (캐시)
	static int  IniLoadBitGate();	// [MENU] LOADBIT_GATE (캐시)
	static int  IniVehDownColor();	// [MENU] VEH_DOWN_COLOR (캐시) 1=에러색 0=미가동(회색)

	// [LGLS 2026-09-22] 콤보 드롭다운 목록 폭을 가장 긴 항목에 맞춘다 (글자 잘림 방지, 사용자 지시)
	//   닫힌 상태의 폭은 rc 가 정하고, 펼쳤을 때는 이 함수가 넓혀 준다.
	static void AutoDroppedWidth(CComboBox& cbx, int nExtra = 24);

public:
	static BOOL ParsingStackerID(CString& strStackerCrane, CString& strStackerStation, CString& strLog, int& nScNum);

public:
	enum {enLengthStn = 4, enLengthLocation = 6, enLengthSKILocation = 10 };
	static BOOL IsValidLocation(int nWarehouse, CString& strLocation);
	static BOOL IsValidLocation(int nWarehouse, CString& strLocation, CString& strStn);
	static BOOL IsValidSKILocation(CString& strSKILocation);
	static BOOL IsDisableLocation(int nWarehouse, CString& strLocation, CString& strStn);
	static BOOL IsDisableSKILocation(CString& strLocation);
	static int	GetStackerNum(int nWarehouse, CString& strLocation);						//&& 추가
	static int	GetBank(CString& strLocation);
	static int	GetBay(CString& strLocation);
	static int	GetLevel(CString& strLocation);
	static CString GetStageLocation(int nStage);
	static BOOL ReverseBank(CString& strLocation);

public:
	enum { enLengthControlID = 10 };
	enum { enLengthControlID_8 = 8 };
	enum { enLengthControlMCNO = 3 };
	static BOOL IsValidControlID(CString& strCID);
	static BOOL IsValidControlMCNO(CString& strMC_NO);
	static int	GetWarehouse(CString& strCID);
	static int	GetFloor(CString& strCID);
	static int  GetEquipment(CString& strCID);
	static int  GetEquipNum(CString& strCID);
	static int	GetJobTypeFromInv(char chType);
	static int	GetJobTypeFromInv(int nMesJobType);
	static BOOL GetStoStation(int nBcrNum);

public:
	static void SetComboBoxWarehouse(CComboBox& rComboBox);
	static void SetComboBoxJobType(CComboBox& rComboBox);
//	static void SetComboBoxGenCode(CComboBox& rComboBox);
	static void SetComboBoxFloor(CComboBox& rComboBox);

public:
	static CString SetSpreadComboBoxJobType();
	static int GetSpreadRowValueToComboBoxIndex(CString strComboBoxEnum, CString strSpreadValue);

public:
	// [LGLS 2026-09-23] 트랙번호를 화면에 몇 자리로 보일지 (사용자 지시).
	//   Ecs.ini [MENU] TRACK_NO_DIGITS : 2 = 뒤 2자리(기본) · 3 = 세 자리 · 0 = 자르지 않음
	static int     TrackNoDigits();
	// [LGLS 2026-09-29] 화면 배율(%). 4K 모니터링 TV 대응 (사용자 지시).
	//   Ecs.ini [DISPLAY] UI_SCALE : 0(기본) 이면 화면 높이로 자동, 아니면 그 값을 쓴다.
	static int     UiScale();
	// 배율을 먹인 픽셀 값 (100% 기준 치수를 넣는다)
	static int     UiPx(int nPx100);
	// [LGLS 2026-10-01] Windows 화면 배율(%) - 96dpi = 100, 300% = 300 (사용자 지시 : 4K@300% 대응).
	//   대화상자·리본은 Windows 가 이 배율로 키운다. 그 안의 픽셀 치수(열 폭 등)는 DpiPx 로 맞춘다.
	static int     DpiPct();
	static int     DpiPx(int nPx100);
	static CString TrimTrackNo(const CString& strNo);
	static int GetStationNumByTrackNum(int nTrackNum);
	static int GetTrackNumByFloor(int nTrackNum);
	static int CenterEquipFloor(int nCenterEquipNum);
	
public:
	// 입력된 문자열을 항목별로 분리하여 문자열 배열로 반환
	static void Split(CString strSrc, CStringArray& strDest, LPCTSTR lpszInd);
	// CRC16 구하기
	static unsigned short GetCRC16(unsigned char* uszData, unsigned short nSize);
	
public:
//	static void SetTogleButton(CSpreadSheet* pSpread, BOOL bCondition, CString strTogle1, CString strTogle2, int nCol, int nTagNum);
//	static void SetSpreadDefaultOneRow(CSpreadSheet* pSpread, CString strSubject, CString strData	, int& nRow, BOOL bCellSpan=FALSE, int nSpanCol=0, int nSpanColNum=0, int nMidIndex=0);
//	static void SetSpreadDefaultOneRow(CSpreadSheet* pSpread, CString strSubject, int nData			, int& nRow, BOOL bCellSpan=FALSE, int nSpanCol=0, int nSpanColNum=0, int nMidIndex=0);
//	static void SetTrayInfoToSpread(CSpreadSheet* pSpread, CJobItem* pJobItem1, CJobItem* pJobItem2 = NULL);


public:
//	static void SetSpreadColSize(CSpreadSheet* pSpread, int pColArgs...);
	static WORD CreateStatusData( int bitParm0...);

public:
	static CString GetIniStringFromPath(CString pstrPath, CString pstrKey, int penLang = 0);
	static CString GetIniStringFromPath_FONT_LOAD(CString pstrPath, CString pstrKey, int penLang = 0);
	
	static CString GetIniStringWH_TYP(CString pstrDefault = _T("10"));

public:
	static void GetComBoBoxData(CComboBoxWrapper& cbx, CString& strVal, int nlength = 0);
	static bool BindCombo(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, BOOL pbIsAll = FALSE);
	// [LGLS 2026-08-23] 조회 콤보에서 선택 키 얻기.
	//   조회 콤보는 CBS_DROPDOWN(직접 입력 가능)이라 목록에서 고르지 않으면 GetCurSel()이 -1 이 되고,
	//   그러면 조건이 통째로 빠져 필터가 걸리지 않는다(송수신자 W2E 를 골라도 전부 나오던 문제).
	//   -1 이면 표시 문자열로 항목을 되찾아 키를 돌려준다.
	static CString GetComboKey(CComboBoxWrapper& cbx);
	static bool BindCombo_STN_KIND(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, BOOL pbIsAll = FALSE);
	static bool BindComboPtr(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG);
	static bool BindCombo_ViewUsageRackDlg(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, CString strAGING_TYP);
	static bool BindCombo_SC_NO(CComboBox& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, CString strAGING_TYP);
	static bool BindCombo_CELL_SC_NO(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, CString strAGING_TYP, CString strSC_NO);
	static bool BindCombo_SC_HS_DEF(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, CString strSC_NO, CString strJOB_TYP);
	static bool BindCombo_SC_HS_DEF_DEST(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, CString strSC_NO);
	static bool BindCombo_SC_HS_DEF_DEST_SPREAD(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, CString strSC_NO);
	static BOOL BindCombo_SC_NO_MANUAL(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, CString strAGING_TYP, CString strSC_NO);
	// [LGLS 2026-09-03] RGV 정차 트랙(출발지/도착지) - 트랙번호로 표시
	static bool BindCombo_RTV_TRACK(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG);
	// [LGLS 2026-09-03] 표시 폭 기준 글자수(한글 등 전각은 2자) - 그리드 열 폭 계산용
	static int DispLen(const CString& str);
	// [LGLS 2026-09-03] 크레인 N호기의 H/S 트랙(해당 S/C측 C/V 의 두 트랙) - CV_DATA 이름 기준
	static bool BindCombo_SC_HS_TRACK(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, int nScIdx);
	static BOOL BindCombo_RTV_NO(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG);
	// [LGLS 2026-09-22] strExcludeMc : 목록에서 뺄 MC_NO. 콤마로 여럿 줄 수 있다 (예 _T("124,130")).
	static bool SetBindCombo_DEST_POS_DEF(CComboBoxWrapper& cbx, CEcsDoc *pDoc, LPCTSTR strExcludeMc = _T(""));
	static bool BindSpreadCommonCode(CString pCDX_CD, CString pCCD_NM_XXX, CString& pCCD_CD, CEcsDoc *pDoc);

public:
	static void CellMasking( CString& pstrCELL_NO_TO );
	static CString GetCommonCode(CString& strSql, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG);
	static CString GetEng(CString& strLang, CEcsDoc* pDoc, int nLang);
	static CString GetCommonCodeLang( CString pstrSql, int pnLang );
	static CTime ConvertCStringToCTime(CString pString);
	static CTime ConvertCStringToCTime_Time(CString pString);
	static CTime ConvertCStringToCTime_Date(CString pString);
	static COleDateTime ConvertCStringToCOleDateTime(CString pString);
	static void GetColumnName(CStringArray& pArrColName, CString pString);

	// [LGLS 2026-08-01] 기준 행(라벨/값) 바로 아래에 두 행을 런타임 생성하고 담고 있는 그룹박스·창을 그만큼 늘린다.
	//   nLblAbove : 행 간격 산출용(기준 행 바로 위 라벨). pGrpIds : 함께 늘릴 그룹박스 ID 배열.

	// [LGLS 2026-08-01] 조회 조건 입력칸(라벨+편집) 1쌍을 런타임 생성. 스타일=nRef*, 위치=nPos*(숨긴 예비칸 활용).
	// [LGLS 2026-08-05] observables.tsv(설비 PLC 주소표)에서 실주소를 조회 (예: D0106/M0310/R0300)
	static CString GetObsAddr(CString pstrOwner, CString pstrName);
	// [LGLS 2026-09-10] 구 ECS 원본 표기(W/B/R + 주소) 그대로. 실제주소로 바꾸지 않는다.
	static CString GetObsAddrEz(CString pstrOwner, CString pstrName);
	static void AddFilterField(CWnd* pDlg, int nLblAboveRow, int nLblRow, int nValRow,
	                           LPCTSTR szText, int nLblId, int nEdtId, CPtrArray& arKeep);
	static void AddTwoRowsBelow(CWnd* pDlg, int nLblAbove, int nLbl, int nVal,
	                            LPCTSTR szText1, int nLbl1, int nVal1,
	                            LPCTSTR szText2, int nLbl2, int nVal2,
	                            const int* pGrpIds, int nGrpCnt, CPtrArray& arKeep);
	static void RenameColumn(CStringArray& pColArray, int pLang, CStringArray& pColReName);
	static CString QuotLikeLR( CString pStr );
	static CString QuotLikeL( CString pStr );
	static CString QuotLikeR( CString pStr );

};
