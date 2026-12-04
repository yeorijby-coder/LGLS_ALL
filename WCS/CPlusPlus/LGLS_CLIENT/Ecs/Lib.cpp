// Lib.cpp: implementation of the CLib class.
//

#include "StdAfx.h"
#include "Ecs.h"
#include "EcsDoc.h"
#include "Lib.h"
#include "MainFrm.h"
#include "EcsView.h"
#include "RecordSetWrap.h"
#include "AdoDB.h"
#include <afxmt.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif



CString CLib::GetTupleKeyEQP_ECD_MST(CString pstrEQP_TYP, CString pstrERROR_CODE)
{
   CString strTemp = _T("");
   strTemp.Format(_T("%s#%04s"), pstrEQP_TYP, pstrERROR_CODE);
   return strTemp;
}


// [LGLS 2026-09-17] PLC 알람 리스트(260917) 기준 73 좌측 렉 이중입고 / 74 우측 렉 이중입고 / 75 공출고.
//   종전 SFA 코드표(54/55, 58/59)로 되돌리려면 Ecs.ini [SC_ERR] DUAL_CODES=54,55 / EMPTY_CODES=58,59
BOOL CLib::IsCodeInList(CString strList, CString strErr)
{
   strErr.Trim();
   int nCode = _ttoi(strErr);
   if (nCode <= 0) return FALSE;
   int nPos = 0;
   CString strTok = strList.Tokenize(_T(", "), nPos);
   while (!strTok.IsEmpty())
   {
      if (_ttoi(strTok) == nCode) return TRUE;
      strTok = strList.Tokenize(_T(", "), nPos);
   }
   return FALSE;
}

// ===== [LGLS 2026-12-04] 공통 설정 표 ECS_OPTION =====
//   수집 스레드가 3초마다 읽고, 화면 스레드가 꺼내 쓴다 - 그래서 잠금을 둔다.
static CCriticalSection s_csOpt;
static CMapStringToString s_mapOpt;
static CString s_strOptSig;
static CString s_strOptState;		// 같은 상태는 한 번만 기록
static volatile long s_lOptVer = 0;

static void OptLogState(const CString& strState)
{
	if (strState == s_strOptState) return;
	s_strOptState = strState;
	CLib::UiLog(_T("[OPTION] %s"), (LPCTSTR)strState);
}

void CLib::OptLoad(CAdoDB* pAdo)
{
	if (pAdo == NULL) return;
	try
	{
		// 표가 아직 없는 DB 에서 오류를 되풀이하지 않도록 먼저 있는지 본다.
		int nRowCnt = -1;
		CString strMsg;
		_RecordsetPtr pChk = pAdo->SelectSqlForThread_RecordSet(_T("SELECT name FROM sys.tables WHERE name = 'ECS_OPTION'"), nRowCnt, strMsg);
		if (!strMsg.IsEmpty()) { OptLogState(_T("읽기 실패 - 마지막 값 유지 : ") + strMsg); return; }
		if (nRowCnt == 0 || pChk == NULL) { OptLogState(_T("ECS_OPTION 표가 없음 - 기본값 사용")); return; }

		nRowCnt = -1;
		_RecordsetPtr pRs = pAdo->SelectSqlForThread_RecordSet(
			_T("SELECT SECTION, OPT_KEY, OPT_VALUE FROM ECS_OPTION ORDER BY SECTION, OPT_KEY"), nRowCnt, strMsg);
		if (!strMsg.IsEmpty()) { OptLogState(_T("읽기 실패 - 마지막 값 유지 : ") + strMsg); return; }

		CMapStringToString mapNew;
		CString strSig;
		if (pRs != NULL)
		{
			CRecordSetWrap rsw(pRs);
			for (int i = 0; i < 1000 && pRs->adoEOF == VARIANT_FALSE; i++)
			{
				CString strSec = rsw.GetItem(_T("SECTION"));
				CString strKey = rsw.GetItem(_T("OPT_KEY"));
				CString strVal = rsw.GetItem(_T("OPT_VALUE"));
				strSec.Trim(); strKey.Trim(); strVal.Trim();
				CString strFull = strSec + _T(".") + strKey;
				strFull.MakeUpper();
				mapNew.SetAt(strFull, strVal);
				strSig += strFull + _T("=") + strVal + _T(";");
				pRs->MoveNext();
			}
		}

		BOOL bChanged = FALSE;
		{
			CSingleLock lock(&s_csOpt, TRUE);
			if (strSig != s_strOptSig)
			{
				s_strOptSig = strSig;
				s_mapOpt.RemoveAll();
				POSITION pos = mapNew.GetStartPosition();
				while (pos != NULL)
				{
					CString k, v;
					mapNew.GetNextAssoc(pos, k, v);
					s_mapOpt.SetAt(k, v);
				}
				::InterlockedIncrement(&s_lOptVer);
				bChanged = TRUE;
			}
		}
		if (bChanged) CLib::UiLog(_T("[OPTION] ECS_OPTION %d건 적용 : %s"), (int)mapNew.GetCount(), (LPCTSTR)strSig);
		s_strOptState = _T("");
	}
	catch (_com_error& e) { OptLogState(CString(_T("ADO 오류 - 마지막 값 유지 : ")) + (LPCTSTR)e.Description()); }
}

CString CLib::OptStr(LPCTSTR pszSection, LPCTSTR pszKey, LPCTSTR pszDef)
{
	CString strFull; strFull.Format(_T("%s.%s"), pszSection, pszKey);
	strFull.MakeUpper();
	CString strVal;
	CSingleLock lock(&s_csOpt, TRUE);
	if (s_mapOpt.Lookup(strFull, strVal)) return strVal;
	return CString(pszDef);
}

int CLib::OptInt(LPCTSTR pszSection, LPCTSTR pszKey, int nDef)
{
	CString strVal = OptStr(pszSection, pszKey, _T(""));
	return strVal.IsEmpty() ? nDef : _ttoi(strVal);
}

long CLib::OptVersion() { return s_lOptVer; }

CString CLib::ScErrTyp()
{
	return OptStr(_T("SC_ERR"), _T("ERR_TYP"), _T("SC_LGLS"));
}

CString CLib::ErrCodeText(CEcsDoc* pDoc, CString strEqpTyp, CString strErr)
{
   strErr.Trim();
   if (strErr.IsEmpty() || _ttoi(strErr) == 0) return strErr;
   // [LGLS 2026-09-21] 표시 형식 "[코드]문구" (사용자 지시). 코드표 키는 4자리 0채움이라 자리수가 다른 값(82, 00082)도 맞춰 찾는다.
   CString strCode; strCode.Format(_T("%04d"), _ttoi(strErr));
   CString strHead = _T("[") + strCode + _T("]");
   if (pDoc == NULL || pDoc->m_pErrorMst == NULL || pDoc->m_pErrorMst->m_Map == NULL) return strHead;
   CEQP_ECD_MST* p = NULL;
   if (!pDoc->m_pErrorMst->m_Map->Lookup(GetTupleKeyEQP_ECD_MST(strEqpTyp, strCode), p) || p == NULL)
   {
      if (!pDoc->m_pErrorMst->m_Map->Lookup(GetTupleKeyEQP_ECD_MST(strEqpTyp, strErr), p) || p == NULL)
      {
         static CString s_strLastMiss;	// 같은 코드는 한 번만 남긴다(상태창은 1초마다 갱신)
         CString strMiss = strEqpTyp + _T("#") + strCode;
         if (strMiss != s_strLastMiss)
         {
            s_strLastMiss = strMiss;
            UiLog(_T("[ERRMST] 문구 없음 %s (코드표 %d건)"), (LPCTSTR)strMiss, (int)pDoc->m_pErrorMst->m_Map->GetCount());
         }
         return strHead;
      }
   }
   int nLang = (int)pDoc->m_enLang;
   CString strMsg = (nLang >= 0 && nLang < p->m_MSG.GetSize()) ? p->m_MSG[nLang] : _T("");
   strMsg.Trim();
   if (strMsg.IsEmpty() || strMsg == _T("0")) { strMsg = p->m_MSG[EN_KOR]; strMsg.Trim(); }
   if (strMsg.IsEmpty() || strMsg == _T("0")) return strHead;
   return strHead + strMsg;
}

// [LGLS 2026-09-21] 설비 대화상자 EDIT 흐름 표시 (사용자 지시)
//   대화상자의 모든 EDIT 자식을 훑어, 글자 폭이 칸보다 넓으면 "글자 + 공백 5칸" 을 고리로 돌려 한 틱에 한 글자씩 흘린다.
//   대화상자가 1.5초마다 같은 값을 다시 써도(SetDlgItemText) 원문이 같으면 흐르던 자리를 이어 간다.
//   포커스가 있는 칸(입력 중)은 건드리지 않는다. 항목은 HWND 로 기억하고 창이 사라지면 지운다.
struct CMarqueeEntry { CString strFull; CString strShown; int nOff; };
static CMap<HWND, HWND, CMarqueeEntry*, CMarqueeEntry*> s_mapMarquee;

void CLib::MarqueeTick(CWnd* pDlg)
{
   if (pDlg == NULL || !::IsWindow(pDlg->GetSafeHwnd())) return;
   HWND hFocus = ::GetFocus();
   for (HWND h = ::GetWindow(pDlg->GetSafeHwnd(), GW_CHILD); h != NULL; h = ::GetWindow(h, GW_HWNDNEXT))
   {
      TCHAR szCls[32] = { 0 };
      ::GetClassName(h, szCls, 31);
      if (_tcsicmp(szCls, _T("Edit")) != 0) continue;
      if (!::IsWindowVisible(h) || h == hFocus) continue;
      if (::GetWindowLong(h, GWL_STYLE) & ES_MULTILINE) continue;

      CString strCur;
      int nLen = ::GetWindowTextLength(h);
      ::GetWindowText(h, strCur.GetBuffer(nLen + 1), nLen + 1);
      strCur.ReleaseBuffer();

      CMarqueeEntry* p = NULL;
      if (!s_mapMarquee.Lookup(h, p) || p == NULL) { p = new CMarqueeEntry; p->nOff = 0; s_mapMarquee.SetAt(h, p); }
      // 밖에서 새 글자를 썼다(우리가 마지막에 보인 것도, 원문도 아니다) → 원문 갱신, 처음부터
      if (strCur != p->strShown && strCur != p->strFull) { p->strFull = strCur; p->strShown = strCur; p->nOff = 0; }
      if (p->strFull.IsEmpty()) continue;

      // 글자 폭 측정 (칸의 글꼴로)
      CWnd* pEdit = CWnd::FromHandle(h);
      CRect rc; pEdit->GetClientRect(&rc);
      CDC* pDC = pEdit->GetDC();
      if (pDC == NULL) continue;
      CFont* pFont = pEdit->GetFont();
      CFont* pOld = (pFont != NULL) ? pDC->SelectObject(pFont) : NULL;
      int cxText = pDC->GetTextExtent(p->strFull).cx;
      if (pOld != NULL) pDC->SelectObject(pOld);
      pEdit->ReleaseDC(pDC);

      if (cxText <= rc.Width() - 6)
      {
         // 들어간다 - 흐르던 중이었으면 원문으로 되돌린다
         if (p->strShown != p->strFull) { p->strShown = p->strFull; p->nOff = 0; ::SetWindowText(h, p->strFull); }
         continue;
      }
      CString strLoop = p->strFull + _T("     ");
      p->nOff = (p->nOff + 1) % strLoop.GetLength();
      CString strRot = strLoop.Mid(p->nOff) + strLoop.Left(p->nOff);
      p->strShown = strRot;
      ::SetWindowText(h, strRot);
   }
   // 사라진 창의 항목 정리
   POSITION pos = s_mapMarquee.GetStartPosition();
   while (pos != NULL)
   {
      HWND hKey; CMarqueeEntry* pv;
      s_mapMarquee.GetNextAssoc(pos, hKey, pv);
      if (!::IsWindow(hKey)) { delete pv; s_mapMarquee.RemoveKey(hKey); }
   }
}

BOOL CLib::IsScDualErr(CString strErr)
{
   return IsCodeInList(OptStr(_T("SC_ERR"), _T("DUAL_CODES"), _T("73,74")), strErr);
}

BOOL CLib::IsScEmptyErr(CString strErr)
{
   return IsCodeInList(OptStr(_T("SC_ERR"), _T("EMPTY_CODES"), _T("75")), strErr);
}


BOOL CLib::IsSet(BYTE Byte, int nPos)
{
   DEBUGER_ASSERT_RANGE(nPos, 8);
    BYTE BitFormat = (BYTE)Power(2, nPos);
    return ((Byte & BitFormat) == BitFormat) ? TRUE : FALSE;
}

BOOL CLib::IsSet(WORD Word, int nPos)
{
   DEBUGER_ASSERT_RANGE(nPos, 16);
    WORD BitFormat = (WORD)Power(2, nPos);
    return ((Word & BitFormat) == BitFormat) ? TRUE : FALSE;
}

BOOL CLib::IsSet(DWORD dwWord, int nPos)
{
   DEBUGER_ASSERT_RANGE(nPos, 32);
    DWORD BitFormat = (DWORD)Power(2, nPos);
    return ((dwWord & BitFormat) == BitFormat) ? TRUE : FALSE;
}

BOOL CLib::IsSet(UINT Int, int nPos)
{
   DEBUGER_ASSERT_RANGE(nPos, 32);
    UINT BitFormat = (UINT)Power(2, nPos);
    return ((Int & BitFormat) == BitFormat) ? TRUE : FALSE;
}

void CLib::SetBit(WORD& wValue, int nPos, BOOL bSet)
{
   DEBUGER_ASSERT_RANGE(nPos, 16);
    WORD BitFormat = (WORD)Power(2, nPos);
   if (bSet) wValue |= BitFormat;
   else wValue &= ~BitFormat;
}

int CLib::Power(int x, int y)
{
    if (y == 0) 
      return 1;

   int z = x;
   for (int i=0; i<y-1; ++i)
      z *= x;

    return z;
}

WORD CLib::HexStrToWORD(BYTE* bySrc)
{
   WORD wDest = 0;
   for (int i=0; i<4; i++)
   {
      if (bySrc[i] >= '0' && bySrc[i] <= '9')
         wDest |= bySrc[i] - '0';
      else
         wDest |= bySrc[i] - 'A' + 10;

      if(i!=3) wDest <<= 4;
   }

   return wDest;
}

DWORD CLib::HexStrToDWORD(BYTE* bySrc)
{
   DWORD dwDest = 0;
   for (int i=0; i<8; i++)
   {
      if (bySrc[i] >= '0' && bySrc[i] <= '9')
         dwDest |= bySrc[i] - '0';
      else
         dwDest |= bySrc[i] - 'A' + 10;

      if(i!=7) dwDest <<= 4;
   }

   return dwDest;
}

BYTE CLib::HexStrToBYTE(BYTE* bySrc)
{
   BYTE byDest = 0;
   for(int i = 0; i < 2; i++)
   {
      if( bySrc[i] >= '0' && bySrc[i] <= '9')
         byDest |= bySrc[i] - '0';
      else
         byDest |= bySrc[i] - 'A' + 10;

      if(i == 0)      byDest <<= 4;
   }

   return byDest;
}

BYTE CLib::HexStrToBYTE(BYTE bySrc)
{
   if( bySrc >= '0' && bySrc <= '9' )
      return bySrc - '0';

   if( bySrc >= 'A' && bySrc <= 'F' )
      return bySrc - 'A' + 10;

   if( bySrc >= 'a' && bySrc <= 'f' )
      return bySrc - 'a' + 10;

   return   0;
}

//==============================================================================
//   Desc   : 입력된 16진수값을 문자값으로 반환
//   Date    : 2009.12.16
//   Update   : 
//==============================================================================
char CLib::DecToChar(int nSrc)
{
   switch (nSrc)
   {
      case 0 : return ('0');
      case 1 : return ('1');
      case 2 : return ('2');
      case 3 : return ('3');
      case 4 : return ('4');
      case 5 : return ('5');
      case 6 : return ('6');
      case 7 : return ('7');
      case 8 : return ('8');
      case 9 : return ('9');
      case 10 : return ('A');
      case 11 : return ('B');
      case 12 : return ('C');
      case 13 : return ('D');
      case 14 : return ('E');
      case 15 : return ('F');
      default   : return ('0');
   }
}

CString CLib::ConvertCTimeToOracleDateTimeString(CTime pDate, CTime pTime)
{
   CString strTemp = ConvertCTimeToOracleDateString(pDate) + ConvertCTimeToOracleTimeString(pTime);
   return strTemp;
}

CString CLib::ConvertCTimeToOracleDateString(CTime t)
{
   //CString strTemp = t.Format("%m/%d/%Y %H:%M:%S");
   CString strTemp = t.Format("%Y%m%d");
   return strTemp;
}

CString CLib::ConvertCTimeToOracleTimeString(CTime t)
{
   //CString strTemp = t.Format("%m/%d/%Y %H:%M:%S");
   CString strTemp = t.Format("%H%M%S");
   return strTemp;
}

// [LGLS] MSSQL paging helper: insert " TOP n" after the first SELECT (and optional DISTINCT)
void CLib::ApplyTopN(CString& strSql, CString strN)
{
   int nPos = strSql.Find(_T("SELECT"));
   if (nPos < 0) { return; }
   int nIns = nPos + 6;
   int nDist = strSql.Find(_T("DISTINCT"), nIns);
   if (nDist >= 0)
   {
      CString strBetween = strSql.Mid(nIns, nDist - nIns);
      strBetween.Trim();
      if (strBetween.IsEmpty()) { nIns = nDist + 8; }
   }
   strSql.Insert(nIns, _T(" TOP ") + strN);
}


CTime CLib::ConvertCStringToCTime(CString pString)
{
   //2019-11-06 14:08:52
   int nYear = _wtoi(pString.Left(4));
   int nMon = _wtoi(pString.Mid(5,2));
   int nDay = _wtoi(pString.Mid(8,2));
   int nHour = _wtoi(pString.Mid(11,2));
   int nMin = _wtoi(pString.Mid(14,2));
   int nSec = _wtoi(pString.Mid(17,2));

   CTime tTime(nYear, nMon, nDay, nHour, nMin, nSec);
   
   return tTime;
}


COleDateTime CLib::ConvertCStringToCOleDateTime(CString pString)
{
   //2019-11-06 14:08:52
   int nYear = _wtoi(pString.Left(4));
   int nMon = _wtoi(pString.Mid(5,2));
   int nDay = _wtoi(pString.Mid(8,2));
   int nHour = _wtoi(pString.Mid(11,2));
   int nMin = _wtoi(pString.Mid(14,2));
   int nSec = _wtoi(pString.Mid(17,2));

   COleDateTime tTime(nYear, nMon, nDay, nHour, nMin, nSec);
   
   return tTime;
}

CTime CLib::ConvertCStringToCTime_Time(CString pString)
{
   //2019-11-06 14:08:52
   int nYear = _wtoi(pString.Left(4));
   int nMon = _wtoi(pString.Mid(5,2));
   int nDay = _wtoi(pString.Mid(8,2));
   int nHour = _wtoi(pString.Mid(11,2));
   int nMin = _wtoi(pString.Mid(14,2));
   int nSec = _wtoi(pString.Mid(17,2));

   CTime tTime(nHour, nMin, nSec);
   
   return tTime;
}

CTime CLib::ConvertCStringToCTime_Date(CString pString)
{
   //2019-11-06 14:08:52
   int nYear = _wtoi(pString.Left(4));
   int nMon = _wtoi(pString.Mid(5,2));
   int nDay = _wtoi(pString.Mid(8,2));
   int nHour = _wtoi(pString.Mid(11,2));
   int nMin = _wtoi(pString.Mid(14,2));
   int nSec = _wtoi(pString.Mid(17,2));

   CTime tTime(nYear, nMon, nDay);
   
   return tTime;
}


//==============================================================================
//   Desc   : 입력된 문자값을 10진수값으로 반환
//   Date    : 2009.12.16
//   Update   : 
//==============================================================================
int CLib::CharToDec(char szSrc)
{
   switch (szSrc)
   {
      case '0' : return (0);
      case '1' : return (1);
      case '2' : return (2);
      case '3' : return (3);
      case '4' : return (4);
      case '5' : return (5);
      case '6' : return (6);
      case '7' : return (7);
      case '8' : return (8);
      case '9' : return (9);
      case 'A' : return (10);
      case 'B' : return (11);
      case 'C' : return (12);
      case 'D' : return (13);
      case 'E' : return (14);
      case 'F' : return (15);
      default  : return (0);
   }
}

WORD CLib::SwapToWord(BYTE *pSrc)
{
   return (WORD)(pSrc[1] << 8) | pSrc[0];
}

DWORD CLib::SwapToDWord(BYTE *pSrc)
{
   return (DWORD)(pSrc[3] << 24) | (pSrc[2] << 16) | (pSrc[1] << 8) | pSrc[0];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CString CLib::GetSystemErrMsg(int nErrNo)
{
   LPVOID lpMsgBuf;
   FormatMessage( FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
       NULL,
      nErrNo ? nErrNo : ::GetLastError(),
       MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), // Default language
      (LPTSTR) &lpMsgBuf,
       0,
      NULL 
   );

   CString str;
   str.Format(_T("%s"), (LPCTSTR)lpMsgBuf);
   LocalFree( lpMsgBuf );

   str.TrimRight();

   return str; 
}

CString CLib::GetExceptionString(CException* e)
{
   CString strLog;
   TCHAR szMessage[512] = {0};
   e->GetErrorMessage(szMessage, sizeof(szMessage));
   strLog.Format(_T("%s! [%s]"), e->GetRuntimeClass()->m_lpszClassName, szMessage);
   return strLog;
}

HICON CLib::HICONFromPATH(CString pstrPath)
{

   CImage image;
   image.Load(pstrPath);
   CBitmap bitmap;
   bitmap.Attach(image.Detach());
   BITMAP bmp;
   bitmap.GetBitmap(&bmp);


   HBITMAP hbmMask = ::CreateCompatibleBitmap(::GetDC(NULL), 
      bmp.bmWidth, bmp.bmHeight);

   ICONINFO ii = {0};
   ii.fIcon    = TRUE;
   ii.hbmColor = bitmap;
   ii.hbmMask  = hbmMask;

   HICON hIcon = ::CreateIconIndirect(&ii);
   ::DeleteObject(hbmMask);

   return hIcon;
}

BOOL CLib::IsValidControlID(CString& strCID)
{
   if (strCID.GetLength() != enLengthControlID_8)
   {
      return FALSE;
   }

   return TRUE;
}

BOOL CLib::IsValidControlMCNO(CString& strMC_NO)
{
   if (strMC_NO.GetLength() != enLengthControlMCNO)
   {
      return FALSE;
   }

   return TRUE;
}

int CLib::GetWarehouse(CString& strCID)
{
   DEBUGER_ASSERT_VALID(strCID.GetLength() == enLengthControlID);
   return CConvert::ToInt(strCID.Mid(1, 1));
}

int CLib::GetFloor(CString& strCID)
{
   DEBUGER_ASSERT_VALID(strCID.GetLength() == enLengthControlID);
   return CConvert::ToInt(strCID.Mid(2, 1));
}

int CLib::GetEquipment(CString& strCID)
{
   DEBUGER_ASSERT_VALID(strCID.GetLength() == enLengthControlID);
   return CConvert::ToInt(strCID.Mid(3, 2));
}

int CLib::GetEquipNum(CString& strCID)
{
   DEBUGER_ASSERT_VALID(strCID.GetLength() == enLengthControlID);
   return CConvert::ToInt(strCID.Right(5));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//================================================================================= 
// DESC   : 콤보박스에서 인덱스 찾아오기
// DATE   : 2016 - 06 - 18
// UPDATE : 
//=================================================================================
int CLib::GetSpreadRowValueToComboBoxIndex(CString strComboBoxEnum, CString strSpreadValue)
{
   int nIdx = 0;
   int nIdx2 = 0;
   CString strBuf = _T("");
   int nRt = 0;
   int nTmp = 0;
   BOOL bLast = FALSE;
   CString strCopy = strComboBoxEnum;

   while(TRUE)
   {
      nIdx = strCopy.Find(_T("\t"));
      nIdx2 = strCopy.Find(_T("\t"), nIdx+1);
      if (nIdx2 == -1)
      {
         nIdx2 = strCopy.Find(_T("\n"), nIdx+1);
         bLast = TRUE;
      }

      strBuf = strCopy.Mid(nIdx+1, nIdx2-1);
      if (bLast == FALSE)
      {
         if (strBuf == strSpreadValue)
            return nRt + 1;
      }
      else
      {
         if (strBuf == strSpreadValue)
            return nRt + 1;
      }
         
      nRt++;
      if (strCopy.GetLength() == 0)
         return 0;

      strCopy = strCopy.Mid(strBuf.GetLength()+1, strComboBoxEnum.GetLength() - strBuf.GetLength());
      if (nRt > 30)
         break;
   }

   return 0;
}

int gnJobType[] = {
   enJobTypeAutoSto, enJobTypeAutoRet, enJobTypeAutoPR, enJobTypeAutoR2R, enJobTypeAutoA2A, enJobTypeAutoMove, 
   enJobTypeSemiSto, enJobTypeSemiRet, enJobTypeSemiPR, enJobTypeSemiR2R, /*enJobTypeSemiW2W */ enJobTypeSemiMove, 
};


//==============================================================================
//   Desc   : 입력된 문자열을 항목별로 분리하여 문자열 배열로 반환
//   Date   : 2013.09
//   Update   :
//==============================================================================
void CLib::Split(CString strSrc, CStringArray& strDest, LPCTSTR lpszInd)
{
   int nPos = 0;
   strDest.RemoveAll();
   while (TRUE)
   {
      // End
      if (nPos > 0 && strSrc.Find(lpszInd, nPos) == -1)
      {
         strDest.Add(strSrc.Mid(nPos, strSrc.GetLength() - nPos));
         break;
      }
      strDest.Add(strSrc.Mid(nPos, strSrc.Find(lpszInd, nPos) - nPos));
      nPos = strSrc.Find(lpszInd, nPos) + 1;
      if(nPos == 0){break;}
   }
}

//===========================================================================
//   Desc    : CRC16 값 가져오기
//   Date   : 
//   Update   : 
//===========================================================================
unsigned short CLib::GetCRC16(unsigned char* uszData, unsigned short nSize)
{
   unsigned short   nCRC = 0xFFFF;

   for (unsigned short nIndex = 0; nIndex < nSize; nIndex++)
   {
      nCRC = (nCRC & 0xFF00) | (nCRC ^ (unsigned short)(uszData[nIndex] & 0xFF));

      for (unsigned char bit = 0; bit < 8; bit++)
      {
         if (nCRC & 0x0001)
            nCRC = (nCRC >> 1) ^ 0xA001;
         else
            nCRC >>= 1;
      }
   }

   return(nCRC);
}


/*
void CLib::SetTogleButton(CSpreadSheet* pSpread, BOOL bCondition, CString strTogle1, CString strTogle2, int nCol, int nTagNum)
{
   if (pSpread==NULL)
      return;

   CString strValue = _T("");

    strValue = (bCondition) ? strTogle1 : strTogle2;
   pSpread->SetButton(nCol, strValue);
   pSpread->SetUserCellTag(nCol, CConvert::ToString(nTagNum));
   pSpread->SetColor(nCol, SPREAD_COLOR_NONE, RED);      
}

void CLib::SetSpreadDefaultOneRow(CSpreadSheet* pSpread, CString strSubject, CString strData, int& nRow, BOOL bCellSpan, int nSpanCol, int nSpanColNum, int nMidIndex)
{
   // 스프레드 객체가 널이면 행을 표시하지 않음!
   if (pSpread == NULL)
      return;

   // 제목이 없으면 행을 표시하지 않음!
   if (strSubject == _T(""))
      return;

   CString strValue = _T("");

   // 행추가
   if (nMidIndex == 0)
      pSpread->SetCurrentRow();

   // 제목
   pSpread->SetData(1+nMidIndex, strSubject);   

   // 값
   pSpread->SetData(2+nMidIndex, strData);   

   // 셀병합
   if (bCellSpan == TRUE && nSpanCol != 0 && nSpanColNum != 0)
      pSpread->SetCellSpan(nSpanCol, nSpanColNum);

   nRow = pSpread->m_nCurrentRow;
}

void CLib::SetSpreadDefaultOneRow(CSpreadSheet* pSpread, CString strSubject, int nData, int& nRow, BOOL bCellSpan, int nSpanCol, int nSpanColNum, int nMidIndex)
{
   // 스프레드 객체가 널이면 행을 표시하지 않음!
   if (pSpread == NULL)
      return;

   // 제목이 없으면 행을 표시하지 않음!
   if (strSubject == _T(""))
      return;

   CString strValue = _T("");

   // 행추가
   if (nMidIndex == 0)
      pSpread->SetCurrentRow();

   // 제목
   pSpread->SetData(1+nMidIndex, strSubject);   

   // 값
   pSpread->SetData(2+nMidIndex, nData);   

   // 셀병합
   if (bCellSpan == TRUE && nSpanCol != 0 && nSpanColNum != 0)
      pSpread->SetCellSpan(nSpanCol, nSpanColNum);

   nRow = pSpread->m_nCurrentRow;
}
//*/
BOOL CLib::GetStoStation(int nBcrNum)
{
   switch(nBcrNum)
   {
   case    BCR_NO58 :
   case    BCR_NO62 :
   case    BCR_NO69 : 
   case    BCR_NO17 :
   case    BCR_NO28 : 
   case    BCR_NO42 :      return TRUE;
   default:            break;

   }
   return FALSE;
}

CString CLib::Quot(CString pstrValue)
{
   CString strTemp = _T("");
   strTemp.Format(_T("%c%s%c"), '\'', pstrValue, '\'');
   return strTemp;
}

CString CLib::Concat(CString pstrValue1, CString pstrValue2)
{
   CString strTemp = _T("");
   strTemp.Format(_T("%s%s"), pstrValue1, pstrValue2);
   return strTemp;
}
/*
void CLib::SetSpreadColSize(CSpreadSheet* pSpread, int pColArgs...)
{
   va_list argList;
   va_start(argList, pColArgs);

   for(int nIdxArgs = 0; nIdxArgs < pColArgs; nIdxArgs++)
   {
      int nColSize = va_arg(argList, int);
      pSpread->SetColWidth(nIdxArgs, nColSize);
   }

   va_end(argList);
}
//*/
WORD CLib::CreateStatusData( int bitParm0...)
{
   WORD rtWORD = 0;
   va_list argList;
   va_start(argList, bitParm0);
   

   for(int nIdxArgs = 0; nIdxArgs < bitParm0; nIdxArgs++)
   {
      int nParm = va_arg(argList, int);
      CLib::SetBit(rtWORD,nIdxArgs, (BOOL)nParm);//나중에수정하자
      //rtWORD = rtWORD | (bitParm0 << nIdxArgs);
   }

   va_end(argList);

   return rtWORD;
}

CString CLib::GetIniStringWH_TYP(CString pstrDefault)
{
   CString strReturn = _T("");
   TCHAR szTemp[_MAX_PATH] = {0};
   ::GetPrivateProfileString(_T("WH"), _T("WHTYP"), pstrDefault, szTemp, _MAX_PATH, ECS_INI_FILE);
   strReturn.Format(_T("%s"), szTemp);

   return strReturn;
}

// [LGLS 2026-08-05] observables.tsv 에서 소유자(VEHICLE:11 등)+항목명으로 실주소를 찾는다.
//   표기 : DEVICE_TYPE W->D(워드), B->M(비트), R->R + 16진 주소 (XGT 실전송 규격).
//   파일이 없거나 항목이 없으면 빈 문자열(라벨엔 이름만 표시).
// [LGLS 2026-09-10] 관측 정의(observables.tsv = 구 ECS TB_OBSERVABLE)를 한 번 읽어
//   두 가지로 담아 둔다.
//     s_map   : 실제주소 표기 (W->D, B->M, R->R)
//     s_mapEz : 구 ECS 원본 표기 (W/B/R 그대로)
//   CV 는 트랙 슬롯마다 주소가 갈려 계산으로 못 만든다. 원본을 그대로 쓰는 편이 맞다.
static CMapStringToString s_mapEz;

CString CLib::GetObsAddr(CString pstrOwner, CString pstrName)
{
	static CMapStringToString s_map;
	static BOOL s_bLoaded = FALSE;
	if (!s_bLoaded)
	{
		s_bLoaded = TRUE;
		TCHAR chrFile[MAX_PATH] = {0};
		GetModuleFileName(NULL, chrFile, MAX_PATH);
		CString strPath(chrFile);
		strPath = strPath.Left(strPath.ReverseFind('\\')) + _T("\\observables.tsv");
		CStdioFile f;
		if (f.Open(strPath, CFile::modeRead | CFile::typeText))
		{
			CString line;
			while (f.ReadString(line))
			{
				// UTF-8 BOM 등 머리의 비ASCII 제거
				while (!line.IsEmpty() && (line[0] < 'A' || line[0] > 'Z')) line.Delete(0);
				int nT1 = line.Find('\t'); if (nT1 < 0) continue;
				int nT2 = line.Find('\t', nT1 + 1); if (nT2 < 0) continue;
				CString strOwner = line.Left(nT1);
				CString strName  = line.Mid(nT1 + 1, nT2 - nT1 - 1);
				int nDev = line.Find(_T("DEVICE_TYPE="));
				int nAdr = line.Find(_T("ADDRESS_NO="));
				if (nDev < 0 || nAdr < 0) continue;
				TCHAR chDev = line[nDev + 12];
				CString strAdr;
				for (int k = nAdr + 11; k < line.GetLength(); k++)
				{
					TCHAR c = line[k];
					if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')) strAdr += c;
					else break;
				}
				if (strAdr.IsEmpty()) continue;
				TCHAR chView = (chDev == 'W') ? 'D' : (chDev == 'B') ? 'M' : (chDev == 'R') ? 'R' : '?';
				if (chView == '?') continue;
				CString strVal; strVal.Format(_T("%c%s"), chView, (LPCTSTR)strAdr);
				s_map.SetAt(strOwner + _T("|") + strName, strVal);
				CString strEz;
				strEz.Format(_T("%c%s"), chDev, (LPCTSTR)strAdr);	// 구 ECS 원본 표기
				s_mapEz.SetAt(strOwner + _T("|") + strName, strEz);
			}
			f.Close();
		}
	}
	CString strFound;
	if (s_map.Lookup(pstrOwner + _T("|") + pstrName, strFound)) return strFound;
	return _T("");
}

// [LGLS 2026-09-10] 구 ECS 원본 표기. GetObsAddr 를 한 번은 불러야 표가 채워진다.
CString CLib::GetObsAddrEz(CString pstrOwner, CString pstrName)
{
	GetObsAddr(pstrOwner, pstrName);	// 최초 1회 적재
	CString strFound;
	if (s_mapEz.Lookup(pstrOwner + _T("|") + pstrName, strFound)) return strFound;
	return _T("");
}

CString CLib::GetIniStringFromPath(CString pstrPath, CString pstrKey, int penLang)
{

   TCHAR szTemp[_MAX_PATH] = {0};
   CString strSection = _T("");
   if(penLang == 0){ strSection = _T("kor");}
   else if(penLang == 1){strSection = _T("eng");}
   else if(penLang == 2){strSection = _T("hun");}
   else if(penLang == 3){strSection = _T("chin");}
   else{strSection = _T("eng");}

   CString strReturn = _T("");
   ::GetPrivateProfileString(strSection, pstrKey, _T(""), szTemp, _MAX_PATH, pstrPath);
   strReturn.Format(_T("%s"), szTemp);
   return strReturn;
}

CString CLib::GetIniStringFromPath_FONT_LOAD(CString pstrPath, CString pstrKey, int penLang)
{
   TCHAR szTemp[_MAX_PATH] = {0};
   CString strSection = _T("");
   if(penLang == 0){ strSection = _T("kor");}
   else if(penLang == 1){strSection = _T("eng");}
   else if(penLang == 2){strSection = _T("hun");}
   else if(penLang == 3){strSection = _T("chin");}
   else{strSection = _T("eng");}

   CString strReturn = _T("");
   CString strReversePath = pstrPath.Left(pstrPath.ReverseFind('\\'));
   ::GetPrivateProfileString(strSection, pstrKey, _T(""), szTemp, _MAX_PATH, pstrPath);
   strReturn.Format(_T("%s\\%s\\%s"), strReversePath, strSection, szTemp);
   return strReturn;
}
CString CLib::GetCommonCode(CString& p_strSql, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG)
{
   if(pDoc   == NULL)                     return FALSE;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CStringList strList;
   CString strSql = _T("");
   int nRowCnt = 0, j=0;
   CString strMessage;
   strSql.Format(_T(" SELECT CCD_CD            \n")
              _T("      , CCD_NM_KOR         \n")
              _T("      , CCD_NM_ENG         \n")
              _T("      , CCD_NM_HUN         \n")
              _T("      , CCD_NM_CHIN         \n")
              _T("    FROM COMMON_CODE         \n")
              _T("   WHERE CCD_CD_YN = 'Y'      \n")
              _T("    AND CDX_CD = '%s'           "), strCDX_CD);

   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 

   delete pRsw;
   return strSql;
}

CString CLib::GetEng(CString &strLang, CEcsDoc* pDoc, int nLang)
{
   int nRowCnt = -1;
   CString strSql = _T("");
   CString strTemp, strMessage;
    CString CRLF = _T("\r\n");

   if(pDoc == NULL)            return _T("");

   if (nLang != 1)
   {
      strSql += CRLF + _T("         SELECT CL.TO_LANG_E        \n");
      strSql += CRLF + _T("           FROM CHG_LANG CL         \n");
      if(nLang == 0)
         strSql += CRLF + _T("          WHERE CL.FROM_LANG = '") + strLang + _T("'\n");
      else if(nLang == 2)
         strSql += CRLF + _T("          WHERE CL.TO_LANG_H = '") + strLang + _T("'\n");
      else if(nLang == 3)
         strSql += CRLF + _T("          WHERE CL.TO_LANG_C = '") + strLang + _T("'\n");
   }
   else
      return strLang;
   _RecordsetPtr pRspEqpData = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRswEqpDataWrap = new CRecordSetWrap(pRspEqpData); 


   if(nRowCnt < 1)
   {   
      if(pRswEqpDataWrap != NULL)
      {
         nRowCnt = 0;
         delete pRswEqpDataWrap;   
      }
      return _T("");
   }
   pRswEqpDataWrap->MoveFirst();

   
   strLang = pRswEqpDataWrap->GetItem(_T("TO_LANG_E"));

   delete pRswEqpDataWrap;

   return strLang;
}

// [LGLS 2026-08-23] 조회 콤보 선택 키 (선언부 주석 참조)
CString CLib::GetComboKey(CComboBoxWrapper& cbx)
{
	if (cbx.GetSafeHwnd() == NULL) return _T("");

	int nSel = cbx.GetCurSel();
	if (nSel < 0)
	{
		CString strText;
		cbx.GetWindowText(strText);
		strText.Trim();
		if (!strText.IsEmpty())
			nSel = cbx.FindStringExact(-1, strText);
	}
	return (nSel >= 0) ? cbx.GetItemKey(nSel) : _T("");
}

bool CLib::BindCombo(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, BOOL pbIsAll)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString strSql;
   CString strCCD_CD, strCCD_NM_VALUE;
   int nRowCnt = 0, j=0;
   CString strMessage;
   cbx.ResetContent();

   strSql.Format(_T(" SELECT CCD_CD, ") + pDoc->NVL + _T("(CCD_NM_KOR, ' ') AS CCD_NM_VALUE      \n")
                _T("    FROM COMMON_CODE										    \n")
                _T("   WHERE CCD_CD_YN = 'Y'										\n")
                _T("    AND CDX_CD = '%s'											\n")
                _T("    AND WH_TYP LIKE '%%%s%%'									\n")
                _T("   ORDER BY CCD_EPR_ORD											\n"), strCDX_CD, pDoc->m_WH_TYP);

   strSql = CLib::GetCommonCodeLang(strSql, (int)pDoc->m_enLang);
   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 
   if(pbIsAll == TRUE)
   {
      cbx.SetItemDataEx(0, _T("ALL"));
      cbx.AddString(_T("ALL"));
   }
   int nAll = (int)pbIsAll;

   CString strTemp = _T("");
   for(int i = 0; i < nRowCnt; i++)
   {
      strCCD_CD = pRsw->GetItem(_T("CCD_CD"));
      strCCD_NM_VALUE = pRsw->GetItem(_T("CCD_NM_VALUE"));

	  strTemp.Format(_T("%s:%s"), strCCD_NM_VALUE, strCCD_CD);
      cbx.SetItemDataEx(i + nAll, strCCD_CD);
      cbx.AddString(strCCD_NM_VALUE);
      //cbx.AddString(strTemp);

      pRsw->MoveNext();
   }

   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}

bool CLib::BindSpreadCommonCode(CString pCDX_CD, CString pCCD_NM_XXX, CString& pCCD_CD, CEcsDoc *pDoc)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString strSql;
   CString strCCD_CD, strCCD_NM_VALUE;
   int nRowCnt = 0, j=0;
   CString strMessage;

   switch(pDoc->m_enLang)
   {
   case EN_KOR:
	   strSql.Format(_T(" SELECT CCD_CD											        \n")
					_T("    FROM COMMON_CODE										    \n")
					_T("   WHERE CCD_CD_YN = 'Y'										\n")
					_T("     AND CDX_CD = '%s'											\n")
					_T("     AND CCD_NM_KOR = '%s'										\n")
					_T("     AND WH_TYP = '%s'											\n"), pCDX_CD, pCCD_NM_XXX, pDoc->m_WH_TYP);
   break;
   case EN_ENG:
	   strSql.Format(_T(" SELECT CCD_CD											        \n")
					_T("    FROM COMMON_CODE										    \n")
					_T("   WHERE CCD_CD_YN = 'Y'										\n")
					_T("     AND CDX_CD = '%s'											\n")
					_T("     AND CCD_NM_ENG = '%s'										\n")
					_T("     AND WH_TYP = '%s'											\n"), pCDX_CD, pCCD_NM_XXX, pDoc->m_WH_TYP);
   break;
   case EN_HUN:
	   strSql.Format(_T(" SELECT CCD_CD											        \n")
					_T("    FROM COMMON_CODE										    \n")
					_T("   WHERE CCD_CD_YN = 'Y'										\n")
					_T("     AND CDX_CD = '%s'											\n")
					_T("     AND CCD_NM_HUN = '%s'										\n")
					_T("     AND WH_TYP = '%s'											\n"), pCDX_CD, pCCD_NM_XXX, pDoc->m_WH_TYP);
   break;
   case EN_CHIN:
	   strSql.Format(_T(" SELECT CCD_CD											        \n")
					_T("    FROM COMMON_CODE										    \n")
					_T("   WHERE CCD_CD_YN = 'Y'										\n")
					_T("     AND CDX_CD = '%s'											\n")
					_T("     AND CCD_NM_CHIN = '%s'										\n")
					_T("     AND WH_TYP = '%s'											\n"), pCDX_CD, pCCD_NM_XXX, pDoc->m_WH_TYP);
   break;
   }

   strSql = CLib::GetCommonCodeLang(strSql, (int)pDoc->m_enLang);
   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 

   pCCD_CD = pRsw->GetItem(_T("CCD_CD"));

   pRsw->MoveNext();

   delete pRsw;
   return true;
}


bool CLib::BindCombo_STN_KIND(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, BOOL pbIsAll)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString strSql;
   CString strCCD_CD, strCCD_NM_VALUE;
   int nRowCnt = 0, j=0;
   CString strMessage;
   cbx.ResetContent();

   strSql.Format(_T(" SELECT MC_NO, ") + pDoc->NVL + _T("(MC_NO_NM, '') AS MC_NO_NM		        \n")
                _T("    FROM CV_DATA											    \n")
                _T("   WHERE WH_TYP = '%s'											\n")
                _T("     AND MC_NO IN (%s)											\n")
                _T("   ORDER BY MC_NO    											\n"), pDoc->m_WH_TYP, strCDX_CD);

   strSql = CLib::GetCommonCodeLang(strSql, (int)pDoc->m_enLang);
   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 
   if(pbIsAll == TRUE)
   {
      cbx.SetItemDataEx(0, _T("ALL"));
      cbx.AddString(_T("ALL"));
   }
   int nAll = (int)pbIsAll;

   for(int i = 0; i < nRowCnt; i++)
   {
      strCCD_CD = pRsw->GetItem(_T("MC_NO"));
      strCCD_NM_VALUE = pRsw->GetItem(_T("MC_NO_NM"));

      cbx.SetItemDataEx(i + nAll, strCCD_CD);
	  if (strCCD_NM_VALUE == "")
	  {
		  cbx.AddString(strCCD_CD);
	  }
	  else
	  {
		  cbx.AddString(strCCD_CD + " - " + strCCD_NM_VALUE);
	  }
      

      pRsw->MoveNext();
   }

   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}

bool CLib::BindComboPtr(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;

   CStringList strList;
   CString strSql;
   CString strCCD_CD, strCCD_NM_KOR, strCCD_NM_ENG, strCCD_NM_HUN, strCCD_NM_CHIN;
   int nRowCnt = 0, j=0;
   CString strMessage;
   strSql.Format(_T(" SELECT CCD_CD, CCD_NM_KOR, ") + pDoc->NVL + _T("(CCD_NM_ENG,CCD_NM_KOR) AS CCD_NM_ENG               \n")
      _T("    , ") + pDoc->NVL + _T("(CCD_NM_HUN,CCD_NM_KOR) AS CCD_NM_HUN, ") + pDoc->NVL + _T("(CCD_NM_CHIN,CCD_NM_KOR) AS CCD_NM_CHIN      \n")
      _T("    FROM COMMON_CODE         \n")
      _T("   WHERE CCD_CD_YN = 'Y'      \n")
      _T("    AND CDX_CD = '%s'         \n")
      _T("    AND WH_TYP LIKE '%%%s%%'   \n")
      _T("   ORDER BY CCD_EPR_ORD            \n"), strCDX_CD, pDoc->m_WH_TYP);

   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 


   wchar_t *szCCD_CD;

   for(int i = 0; i < nRowCnt; i++)
   {
      szCCD_CD = new wchar_t;

      strCCD_CD = pRsw->GetItem(_T("CCD_CD"));
      strCCD_NM_KOR = pRsw->GetItem(_T("CCD_NM_KOR"));
      strCCD_NM_ENG = pRsw->GetItem(_T("CCD_NM_ENG"));
      strCCD_NM_HUN = pRsw->GetItem(_T("CCD_NM_HUN"));
      strCCD_NM_CHIN= pRsw->GetItem(_T("CCD_NM_CHIN"));

      _tcscpy(szCCD_CD, strCCD_CD);

      if (nEN_LANG == 0)
         cbx.AddString(strCCD_NM_KOR);
      else if (nEN_LANG == 1)
         cbx.AddString(strCCD_NM_ENG);
      else if (nEN_LANG == 2)
         cbx.AddString(strCCD_NM_HUN);
      else if (nEN_LANG == 3)
         cbx.AddString(strCCD_NM_CHIN);
         
      cbx.SetItemDataPtr(j++, szCCD_CD);

      pRsw->MoveNext();
   }

   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}


bool CLib::BindCombo_ViewUsageRackDlg(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, CString strAGING_TYP)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;

   CStringList strList;
   CString strSql;
   CString strCCD_CD, strCCD_NM_KOR, strCCD_NM_ENG, strCCD_NM_HUN, strCCD_NM_CHIN;
   CString strBank;
   int nRowCnt = 0;
   CString strMessage;
   cbx.ResetContent();
   
   strSql.Format(_T("       SELECT *                                                \n")
            _T("           FROM (                                                    \n")     
            _T("                 SELECT BANK, SUBSTRING(AGING_TYP,1,3) AS AGING_TYP            \n") // [LGLS] SUBSTR -> SUBSTRING
            _T("                   FROM CELL_MST                                     \n")
            _T("                  WHERE WH_TYP = '%s'                                 \n")
            _T("                ) CM                                             \n")
            _T("          WHERE CM.AGING_TYP = '%s'                                    \n")
            _T("       GROUP BY CM.AGING_TYP, CM.BANK                                 \n")
            _T("       ORDER BY CM.BANK                                             \n")  , pDoc->m_WH_TYP, strAGING_TYP);
   //, strCDX_CD, _T("%"), pDoc->m_WH_TYP, _T("%")
   
   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 

   for(int i = 0; i < nRowCnt; i++)
   {
      /*strCCD_CD = pRsw->GetItem(_T("CCD_CD"));
      strCCD_NM_KOR = pRsw->GetItem(_T("CCD_NM_KOR"));
      strCCD_NM_ENG = pRsw->GetItem(_T("CCD_NM_ENG"));
      strCCD_NM_HUN = pRsw->GetItem(_T("CCD_NM_HUN"));
      strCCD_NM_CHIN= pRsw->GetItem(_T("CCD_NM_CHIN"));

      if (nEN_LANG == 0)
         cbx.AddString(strCCD_NM_KOR);
      else if (nEN_LANG == 1)
         cbx.AddString(strCCD_NM_ENG);
      else if (nEN_LANG == 2)
         cbx.AddString(strCCD_NM_HUN);
      else if (nEN_LANG == 3)
         cbx.AddString(strCCD_NM_CHIN);*/
      strBank = pRsw->GetItem(_T("BANK"));
      cbx.AddString(strBank);
      cbx.SetItemDataEx(i, strBank);

      pRsw->MoveNext();
   }
   
   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}


void CLib::GetComBoBoxData(CComboBoxWrapper& cbx, CString& strVal, int nlength)
{
   int nCurSel = cbx.GetCurSel();
   if (nCurSel == -1)
   {
      cbx.GetWindowText(strVal);
      return;
   }
   
   DWORD bItemDate = cbx.GetItemData(nCurSel);
   TCHAR szBuf[10]= {0};
   switch(nlength)
   {
   case 1:
      wsprintf(szBuf,_T("%ld"), bItemDate);
   case 5:
      wsprintf(szBuf,_T("%5d"), bItemDate);
   default :
      wsprintf(szBuf,_T("%d"), bItemDate);
   }
   strVal = (LPCTSTR)szBuf;
   strVal = strVal.Trim();
  }


bool CLib::BindCombo_SC_NO(CComboBox& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, CString strAGING_TYP)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString srtAAAa;
   srtAAAa.Format(_T("%%")); 
   CString CRLF = _T("\r\n");
   CStringList strList;
   CString strSql;
   CString strCCD_CD, strCCD_NM_VALUE;
   int nRowCnt = 0, j=0;
   CString strMessage;
   cbx.ResetContent();

   /*strSql += CRLF + _T(" SELECT CM.AGING_TYP AS TAIL, CCD_CD, CCD_NM_KOR, COALESCE(CCD_NM_ENG,CCD_NM_KOR) AS CCD_NM_ENG ");
   strSql += CRLF + _T("      , COALESCE(CCD_NM_HUN,CCD_NM_KOR) AS CCD_NM_HUN, COALESCE(CCD_NM_CHIN,CCD_NM_KOR) AS CCD_NM_CHIN ");
   strSql += CRLF + _T("   FROM COMMON_CODE CC JOIN (SELECT AGING_TYP FROM CELL_MST GROUP BY AGING_TYP) CM ");
   strSql += CRLF + _T("                    ON  SUBSTR(CC.CCD_CD,3,1) = SUBSTR(CM.AGING_TYP,5,1) ");
   strSql += CRLF + _T("  WHERE CC.CCD_CD_YN = 'Y' ");
   strSql += CRLF + _T("    AND CC.CDX_CD = ") + CLib::Quot(strCDX_CD);
   strSql += CRLF + _T("    AND CC.WH_TYP LIKE ") + CLib::QuotLikeLR(pDoc->m_WH_TYP);
   if(strAGING_TYP != _T("ALL"))
   {
      strSql += CRLF + _T("    AND CM.AGING_TYP LIKE ") + CLib::QuotLikeR(strAGING_TYP);
   }
   strSql += CRLF + _T("  ORDER BY CC.CCD_EPR_ORD ");*/
   strSql += CRLF + _T(" SELECT CCD_CD, CCD_NM_KOR, ") + pDoc->NVL + _T("(CCD_NM_ENG,CCD_NM_KOR) AS CCD_NM_ENG ");
   strSql += CRLF + _T("      , ") + pDoc->NVL + _T("(CCD_NM_HUN,CCD_NM_KOR) AS CCD_NM_HUN, ") + pDoc->NVL + _T("(CCD_NM_CHIN,CCD_NM_KOR) AS CCD_NM_CHIN ");
   strSql += CRLF + _T("   FROM COMMON_CODE ");
   strSql += CRLF + _T("  WHERE CCD_CD_YN = 'Y' ");
   strSql += CRLF + _T("    AND CDX_CD = ") + CLib::Quot(strCDX_CD);
   strSql += CRLF + _T("    AND WH_TYP LIKE ") + CLib::QuotLikeLR(pDoc->m_WH_TYP);
   if(strAGING_TYP != _T("ALL"))
   {
      strSql += CRLF + _T("    AND CCD_CD LIKE ") + CLib::QuotLikeR(strAGING_TYP);
   }
   strSql += CRLF + _T("  ORDER BY CCD_EPR_ORD ");


   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 

   for(int i = 0; i < nRowCnt; i++)
   {
      strCCD_CD = pRsw->GetItem(_T("CCD_CD"));

      if (nEN_LANG == 0)
      {
         strCCD_NM_VALUE = pRsw->GetItem(_T("CCD_NM_KOR"));
      //   strCCD_NM_VALUE += pRsw->GetItem(_T("TAIL"));
         cbx.AddString(strCCD_NM_VALUE);
      }
      else if (nEN_LANG == 1)
      {
         strCCD_NM_VALUE = pRsw->GetItem(_T("CCD_NM_ENG"));
      //   strCCD_NM_VALUE += pRsw->GetItem(_T("TAIL"));
         cbx.AddString(strCCD_NM_VALUE);
      }
      else if (nEN_LANG == 2)
      {
         strCCD_NM_VALUE = pRsw->GetItem(_T("CCD_NM_HUN"));
      //   strCCD_NM_VALUE += pRsw->GetItem(_T("TAIL"));
         cbx.AddString(strCCD_NM_VALUE);
      }
      else if (nEN_LANG == 3)
      {
         strCCD_NM_VALUE = pRsw->GetItem(_T("CCD_NM_CHIN"));
      //   strCCD_NM_VALUE += pRsw->GetItem(_T("TAIL"));
         cbx.AddString(strCCD_NM_VALUE);
      }

      cbx.SetItemData(j++, CConvert::ToInt(strCCD_CD));
   
      pRsw->MoveNext();
   }
   
   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}


bool CLib::BindCombo_CELL_SC_NO(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, CString strAGING_TYP, CString strSC_NO)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString srtAAAa;
   srtAAAa.Format(_T("%%")); 
   CStringList strList;
   CString strSql;
   CString strCCD_CD, strCCD_NM_VALUE;
   int nRowCnt = 0, j=0;
   CString strMessage;
   cbx.ResetContent();


   strSql.Format(_T("    SELECT CCD_CD, CCD_NM_KOR, ") + pDoc->NVL + _T("(CCD_NM_ENG,CCD_NM_KOR) AS CCD_NM_ENG                         \n")
      _T("                 , ") + pDoc->NVL + _T("(CCD_NM_HUN,CCD_NM_KOR) AS CCD_NM_HUN, ") + pDoc->NVL + _T("(CCD_NM_CHIN,CCD_NM_KOR) AS CCD_NM_CHIN               \n")
      _T("              FROM COMMON_CODE CC                                                                    \n")
      _T("             WHERE CC.CCD_CD_YN = 'Y'                                                               \n")
      _T("               AND CC.CDX_CD = '%s'                                                                  \n")
      _T("               AND CC.WH_TYP LIKE '%s%%'                                                               \n")
      _T("               AND CC.CCD_CD LIKE '%s%%'                                                           \n")
      _T("           ORDER BY CC.CCD_EPR_ORD                                                                         \n")
      , strCDX_CD, pDoc->m_WH_TYP, strAGING_TYP);

   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 
   cbx.SetItemDataEx(0, 0);
   cbx.AddString(_T("ALL"));
   for(int i = 0; i < nRowCnt; i++)
   {
      strCCD_CD = pRsw->GetItem(_T("CCD_CD"));

      if (nEN_LANG == 0)
         strCCD_NM_VALUE = pRsw->GetItem(_T("CCD_NM_KOR"));
      else if (nEN_LANG == 1)
         strCCD_NM_VALUE = pRsw->GetItem(_T("CCD_NM_ENG"));
      else if (nEN_LANG == 2)
         strCCD_NM_VALUE = pRsw->GetItem(_T("CCD_NM_HUN"));
      else if (nEN_LANG == 3)
         strCCD_NM_VALUE = pRsw->GetItem(_T("CCD_NM_CHIN"));

      cbx.AddString(strCCD_NM_VALUE);
      cbx.SetItemDataEx(i + 1, strCCD_CD);

      pRsw->MoveNext();
   }

   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}

// DWORD CLib::GetCStringToDWORD(CString pStr)
// {
//    DWORD var;
//    sscanf(pStr, _T("%u"), &var);
//    return var;
// }
// 
// CString CLib::GetCStringToDWORD_PTR(CString pStr)
// {
// 
// }

// [LGLS 2026-09-03] RGV(RTV) 수동 화면의 출발지/도착지를 트랙번호로 표시한다.
//   기존에는 COMMON_CODE(RTVDepHS/RTVArrHS)의 1~6 이 떠서 실제 지시값
//   (DEPART_TRACK / ARRIVE_TRACK 은 103,107,... 같은 트랙번호)과 맞지 않았다.
//   RGV 가 서는 곳은 트랙 이름에 "RGV" 가 붙은 라인이다.
// [LGLS 2026-09-03] 그리드 열 폭은 글자수로 주는데 한글을 1자로 세면 실제 폭보다 좁아
//   가운데 정렬 글자가 왼쪽으로 넘쳐 붙는다(창고 타입 열). 전각 문자는 2자로 센다.
int CLib::DispLen(const CString& str)
{
	int n = 0;
	for (int i = 0; i < str.GetLength(); i++)
		n += ((unsigned)str.GetAt(i) > 0x7F) ? 2 : 1;
	return n;
}

bool CLib::BindCombo_RTV_TRACK(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG)
{
	if (pDoc == NULL)                 return false;
	if (pDoc->IsConnectDB() == FALSE) return false;

	CString strSql;
	int nRowCnt = 0, j = 0;
	CString strMessage;
	cbx.ResetContent();

	strSql.Format(_T(" SELECT MC_NO, MC_NO_NM              \n")
		_T("   FROM CV_DATA                             \n")
		_T("  WHERE WH_TYP = '%s'                       \n")
		_T("    AND MC_NO_NM LIKE '%%RGV%%'              \n")
		_T("  ORDER BY MC_NO                            \n"), pDoc->m_WH_TYP);

	_RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
	CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);
	pRsw->MoveFirst();

	for (int i = 0; i < nRowCnt; i++)
	{
		CString strMcNo = pRsw->GetItem(_T("MC_NO"));
		CString strNm   = pRsw->GetItem(_T("MC_NO_NM"));
		CString strDisp = strMcNo + _T(" (") + strNm + _T(")");

		cbx.AddString(strDisp);
		cbx.SetItemDataEx(j++, strMcNo);
		pRsw->MoveNext();
	}

	cbx.SetCurSel(0);
	delete pRsw;
	return true;
}

// [LGLS 2026-09-03] 크레인 수동 화면의 H/S(출발/도착위치) 를 CV_DATA 에서 채운다.
//   SC_HS_DEF 는 901/902 두 대 뿐이고 값도 실제 배치와 달라 콤보가 비거나 엉뚱했다.
//   트랙 이름에 "(S/C#N측)" 이 붙은 C/V 의 두 트랙(RGV측/S/C측)을 그 크레인의 H/S 로 본다.
//   항목키 = 트랙번호(MC_NO).
bool CLib::BindCombo_SC_HS_TRACK(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, int nScIdx)
{
	if (pDoc == NULL)                 return false;
	if (pDoc->IsConnectDB() == FALSE) return false;
	cbx.ResetContent();
	if (nScIdx < 1)                   return false;

	CString strSql;
	int nRowCnt = 0, j = 0;
	CString strMessage;

	strSql.Format(_T(" SELECT MC_NO, MC_NO_NM                                              \n")
		_T("   FROM CV_DATA                                                             \n")
		_T("  WHERE WH_TYP = '%s'                                                       \n")
		_T("    AND LEFT(MC_NO_NM, CHARINDEX(' ', MC_NO_NM + ' ')) IN                     \n")
		_T("        (SELECT DISTINCT LEFT(MC_NO_NM, CHARINDEX(' ', MC_NO_NM + ' '))      \n")
		_T("           FROM CV_DATA WHERE WH_TYP = '%s' AND MC_NO_NM LIKE '%%S/C#%d측%%') \n")
		_T("  ORDER BY MC_NO                                                            \n"),
		pDoc->m_WH_TYP, pDoc->m_WH_TYP, nScIdx);

	_RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
	CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);
	pRsw->MoveFirst();
	for (int i = 0; i < nRowCnt; i++)
	{
		CString strMcNo = pRsw->GetItem(_T("MC_NO"));
		CString strNm   = pRsw->GetItem(_T("MC_NO_NM"));
		cbx.AddString(strMcNo + _T(" (") + strNm + _T(")"));
		cbx.SetItemDataEx(j++, strMcNo);
		pRsw->MoveNext();
	}
	cbx.SetCurSel(0);
	delete pRsw;
	return true;
}

bool CLib::BindCombo_SC_HS_DEF(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, CString strSC_NO, CString strJOB_TYP)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString strSql;
   CString strHS_NO;
   CString strHS_MC_NO;
   CString strMC_NO_NM;
   CString strPOS;
   int nRowCnt = 0, j = 0;
   CString strMessage;
   cbx.ResetContent();
   
    strSql.Format(_T(" SELECT SHD.HS_NO	AS HS_NO																				 \n")
		_T("                 ,SHD.HS_MC_NO	AS HS_MC_NO																			 \n")
		_T("                 ,CD.MC_NO_NM AS MC_NO_NM																			 \n")
       _T("           FROM SC_HS_DEF SHD																						 \n")
	   _T("           LEFT OUTER JOIN CV_DATA CD																				 \n")
	   _T("                        ON SHD.HS_MC_NO = CD.MC_NO																	 \n")
       _T("          WHERE SHD.WH_TYP = '%s'																					 \n")
        _T("            AND SHD.SC_NO = '%s'																					 \n")
		_T("            AND CASE WHEN '%s' = '1' THEN SHD.HS_NO IN ('01','03')													 \n")
		_T("            		 WHEN '%s' = '2' THEN SHD.HS_NO IN ('02','04','05','06','07','08','09','10','11')                \n")
		_T("            						  ELSE 1 = 1 END																 \n")
        _T("         ORDER BY SHD.HS_NO          \n"), pDoc->m_WH_TYP, strSC_NO, strJOB_TYP, strJOB_TYP);

   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 

   for(int i = 0; i < nRowCnt; i++)
   {
      strHS_NO = pRsw->GetItem(_T("HS_NO"));
	  strHS_MC_NO = pRsw->GetItem(_T("HS_MC_NO"));
	  strMC_NO_NM = pRsw->GetItem(_T("MC_NO_NM"));
	  strPOS = strHS_MC_NO + _T(" (") + strMC_NO_NM + _T(")");
      
      cbx.AddString(strPOS);
	  cbx.SetItemDataEx(j++, strHS_NO);

      pRsw->MoveNext();
   }
   
   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}

bool CLib::BindCombo_SC_HS_DEF_DEST_SPREAD(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, CString strSC_NO)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString strSql;
   CString strHS_NO;
   int nFind = 0;
   int nRowCnt = 0, j = 0;
   CString strMessage;
   CString CRLF = _T("\r\n");
   cbx.ResetContent();

   strSql = _T("");
   strSql += CRLF + _T("");
   strSql += CRLF + _T(" SELECT ") + pDoc->NVL + _T("(DEST_DEF_DAT, '0,') AS DEST_DEF_DAT");
   strSql += CRLF + _T("   FROM SC_HS_DEF SHD ");
   strSql += CRLF + _T("  WHERE WH_TYP = ") + CLib::Quot(pDoc->m_WH_TYP);
   strSql += CRLF + _T("    AND SC_NO = ( SELECT CCD_CD FROM COMMON_CODE WHERE CDX_CD = 'CELL_SC_NO' AND WH_TYP LIKE '%' + ");	// [LGLS] || -> +
   strSql += CRLF + _T("                                                                                                ") + CLib::Quot(pDoc->m_WH_TYP);
   strSql += CRLF + _T("                                                                                                           + '%'");	// [LGLS] || -> +
   strSql += CRLF + _T("                                                                             AND CCD_NM_KOR = ") + CLib::Quot(strSC_NO);
#if ORACLE
   strSql += CRLF + _T("                                                                             AND ROWNUM = 1 )");
#endif
#if POSTGRESQL
   strSql += CRLF + _T("                                                                             LIMIT 1 )");
#elif MSSQL
   strSql += CRLF + _T("                                                                             )");	// [LGLS]
   strSql.Replace(_T("( SELECT CCD_CD FROM COMMON_CODE"), _T("( SELECT TOP 1 CCD_CD FROM COMMON_CODE"));	// [LGLS] TOP 1 instead of LIMIT 1
#endif
   strSql += CRLF + _T("    AND HS_NO IN ('03', '06')");

   strSql = CLib::GetCommonCodeLang(strSql, (int)pDoc->m_enLang);

   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 

   for(int i = 0; i < nRowCnt; i++)
   {
      strHS_NO = pRsw->GetItem(_T("DEST_DEF_DAT"));
      int nFind = strHS_NO.Replace(_T(","), _T(""));
      for(int nIdx = 0; nIdx < nFind; nIdx++)
      {
         cbx.AddString(strHS_NO.Mid(nIdx * 5, 5));
         cbx.SetItemDataEx(nIdx, strHS_NO.Mid(nIdx * 5, 5));
      }
      pRsw->MoveNext();
   }

   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}


bool CLib::BindCombo_SC_HS_DEF_DEST(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG, CString strSC_NO)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString strSql;
   CString strHS_NO;
   int nFind = 0;
   int nRowCnt = 0, j = 0;
   CString strMessage;
   CString strHS_NO_SQL;
   cbx.ResetContent();
   

   if (pDoc->m_WH_TYP == _T("10"))
   {
      strHS_NO_SQL = _T("'03', '06'");
   }
   else
   {
      strHS_NO_SQL = _T("'02', '04'");
   }
    strSql.Format(_T(" SELECT *                  \n")
        _T("           FROM SC_HS_DEF            \n")
        _T("          WHERE WH_TYP = '%s'         \n")
        _T("            AND SC_NO = '%s'              \n")
        _T("            AND HS_NO IN (%s)              \n")
        _T("         ORDER BY SC_NO                 \n"), pDoc->m_WH_TYP, strSC_NO, strHS_NO_SQL);


   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);

   pRsw->MoveFirst(); 

   for(int i = 0; i < nRowCnt; i++)
   {
      strHS_NO = pRsw->GetItem(_T("DEST_DEF_DAT"));
      int nFind = strHS_NO.Replace(_T(","), _T(""));
      for(int nIdx = 0; nIdx < nFind; nIdx++)
      {
         cbx.AddString(strHS_NO.Mid(nIdx * 5, 5));
         cbx.SetItemDataEx(nIdx, strHS_NO.Mid(nIdx * 5, 5));
      }
      pRsw->MoveNext();
   }
   
   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}

// [LGLS 2026-08-04] 조회 조건 입력칸(라벨+편집) 1쌍을 **보이는 행의 바로 아래**에 런타임 생성한다.
//   숨겨둔 예비 컨트롤을 자리표로 쓰던 방식을 버리고, 실제 보이는 행들의 좌표로 계산한다.
//     nLblAboveRow / nLblRow : 행 높이를 구할 두 라벨(위 행 -> 기준 행)
//     nValRow                : 열 위치(x/width)와 편집 스타일을 가져올 기준 행의 값 컨트롤
//   *라벨은 CStatic 이 아닌 CWnd 로 만든다 - CSkinDialog::OnCtlColor 가 IsKindOf(CStatic) 에
//    NULL 브러시를 돌려주어 배경이 다르게 칠해지기 때문.
void CLib::AddFilterField(CWnd* pDlg, int nLblAboveRow, int nLblRow, int nValRow,
                          LPCTSTR szText, int nLblId, int nEdtId, CPtrArray& arKeep)
{
	if (pDlg == NULL) return;
	CWnd* pAbove = pDlg->GetDlgItem(nLblAboveRow);
	CWnd* pLbl   = pDlg->GetDlgItem(nLblRow);
	CWnd* pVal   = pDlg->GetDlgItem(nValRow);
	if (pLbl == NULL || pVal == NULL) return;

	CRect rcAbove, rcLbl, rcVal;
	pLbl->GetWindowRect(&rcLbl); pDlg->ScreenToClient(&rcLbl);
	pVal->GetWindowRect(&rcVal); pDlg->ScreenToClient(&rcVal);

	int nPitch = rcLbl.Height() + 8;
	if (pAbove != NULL)
	{
		pAbove->GetWindowRect(&rcAbove); pDlg->ScreenToClient(&rcAbove);
		if (rcLbl.top - rcAbove.top > 0) nPitch = rcLbl.top - rcAbove.top;
	}

	// 새 행 : 라벨은 기준 라벨 그대로, 값은 기준 값의 x 범위 + 라벨의 y 범위(콤보박스여도 높이가 튀지 않게)
	CRect rcNewL = rcLbl;
	CRect rcNewV(rcVal.left, rcLbl.top, rcVal.right, rcLbl.bottom);
	rcNewL.OffsetRect(0, nPitch);
	rcNewV.OffsetRect(0, nPitch);

	DWORD dwLStyle = (pLbl->GetStyle() | WS_CHILD | WS_VISIBLE) & ~(WS_TABSTOP | WS_GROUP);
	DWORD dwLEx    = pLbl->GetExStyle();

	TCHAR szCls[64]; szCls[0] = 0;
	::GetClassName(pVal->GetSafeHwnd(), szCls, sizeof(szCls)/sizeof(szCls[0]) - 1);
	BOOL  bValEdit = (_tcsicmp(szCls, _T("Edit")) == 0);
	DWORD dwEStyle = bValEdit ? (pVal->GetStyle() | WS_CHILD | WS_VISIBLE | WS_TABSTOP)
	                          : (WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_LEFT | ES_AUTOHSCROLL);
	DWORD dwEEx    = bValEdit ? pVal->GetExStyle() : 0;

	CWnd* pNewL = new CWnd();
	pNewL->CreateEx(dwLEx, _T("STATIC"), szText, dwLStyle, rcNewL, pDlg, nLblId);
	if (pLbl->GetFont() != NULL) pNewL->SetFont(pLbl->GetFont());
	arKeep.Add(pNewL);

	CEdit* pNewE = new CEdit();
	pNewE->CreateEx(dwEEx, _T("EDIT"), _T(""), dwEStyle, rcNewV, pDlg, nEdtId);
	if (pVal->GetFont() != NULL) pNewE->SetFont(pVal->GetFont());
	arKeep.Add(pNewE);
}

// [LGLS 2026-08-01] 기준 행(라벨/값) 바로 아래에 두 행을 런타임 생성한다.
//   rc 대화상자 템플릿을 고치지 않고(리소스는 UTF-16 이라 편집 사고가 잦다) 실행 시점 좌표로 처리한다.
//   ① 기준 행 위 라벨과의 간격으로 행 높이를 구하고 ② 그룹박스 아래 컨트롤을 2행만큼 내린 뒤
//   ③ 그룹박스와 창 높이를 늘리고 ④ 새 라벨/값 컨트롤을 만든다.
void CLib::AddTwoRowsBelow(CWnd* pDlg, int nLblAbove, int nLbl, int nVal,
                           LPCTSTR szText1, int nLbl1, int nVal1,
                           LPCTSTR szText2, int nLbl2, int nVal2,
                           const int* pGrpIds, int nGrpCnt, CPtrArray& arKeep)
{
	if (pDlg == NULL) return;
	CWnd* pAbove = pDlg->GetDlgItem(nLblAbove);
	CWnd* pLbl   = pDlg->GetDlgItem(nLbl);
	CWnd* pVal   = pDlg->GetDlgItem(nVal);
	if (pLbl == NULL || pVal == NULL) return;

	CRect rcLbl, rcVal, rcAbove;
	pLbl->GetWindowRect(&rcLbl); pDlg->ScreenToClient(&rcLbl);
	pVal->GetWindowRect(&rcVal); pDlg->ScreenToClient(&rcVal);

	int nPitch = rcLbl.Height() + 4;
	if (pAbove != NULL)
	{
		pAbove->GetWindowRect(&rcAbove); pDlg->ScreenToClient(&rcAbove);
		if (rcLbl.top - rcAbove.top > 0) nPitch = rcLbl.top - rcAbove.top;
	}
	int nGrow = nPitch * 2;

	// 그룹박스 최하단(확장 전) 아래의 컨트롤을 전부 내린다.
	int nGrpBottom = 0;
	int i;
	for (i = 0; i < nGrpCnt; i++)
	{
		CWnd* pGrp = pDlg->GetDlgItem(pGrpIds[i]);
		if (pGrp == NULL) continue;
		CRect rc; pGrp->GetWindowRect(&rc); pDlg->ScreenToClient(&rc);
		if (rc.bottom > nGrpBottom) nGrpBottom = rc.bottom;
	}
	if (nGrpBottom > 0)
	{
		for (CWnd* pChild = pDlg->GetWindow(GW_CHILD); pChild != NULL; pChild = pChild->GetWindow(GW_HWNDNEXT))
		{
			CRect rc; pChild->GetWindowRect(&rc); pDlg->ScreenToClient(&rc);
			if (rc.top >= nGrpBottom - 2)
			{
				rc.OffsetRect(0, nGrow);
				pChild->MoveWindow(rc);
			}
		}
	}

	// 그룹박스 확장
	for (i = 0; i < nGrpCnt; i++)
	{
		CWnd* pGrp = pDlg->GetDlgItem(pGrpIds[i]);
		if (pGrp == NULL) continue;
		CRect rc; pGrp->GetWindowRect(&rc); pDlg->ScreenToClient(&rc);
		rc.bottom += nGrow;
		pGrp->MoveWindow(rc);
	}

	// 창 확장
	CRect rcWin; pDlg->GetWindowRect(&rcWin);
	pDlg->SetWindowPos(NULL, 0, 0, rcWin.Width(), rcWin.Height() + nGrow, SWP_NOMOVE | SWP_NOZORDER);

	// 새 행 생성 : 기준 행의 컨트롤 스타일을 그대로 복제해 다른 행과 똑같이 보이게 한다.
	//   *라벨은 CStatic 이 아닌 CWnd 로 만든다 - CSkinDialog::OnCtlColor 가
	//     IsKindOf(CStatic) 인 컨트롤에 NULL 브러시를 돌려주어 배경이 다르게 칠해지기 때문.
	//     rc 로 만든 라벨은 GetDlgItem 이 임시 CWnd 를 주므로 이 분기를 타지 않는다.
	//   *값은 기준 값 컨트롤(EDIT)의 스타일/확장스타일을 복제한 읽기전용 CEdit.
	CFont* pFontL = pLbl->GetFont();
	CFont* pFontV = pVal->GetFont();
	LPCTSTR szTxt[2] = { szText1, szText2 };
	int nIdL[2] = { nLbl1, nLbl2 };
	int nIdV[2] = { nVal1, nVal2 };

	DWORD dwLStyle = (pLbl->GetStyle() | WS_CHILD | WS_VISIBLE) & ~(WS_TABSTOP | WS_GROUP);
	DWORD dwLEx    = pLbl->GetExStyle();

	TCHAR szCls[64]; szCls[0] = 0;
	::GetClassName(pVal->GetSafeHwnd(), szCls, sizeof(szCls)/sizeof(szCls[0]) - 1);
	BOOL  bValEdit = (_tcsicmp(szCls, _T("Edit")) == 0);
	DWORD dwVStyle = bValEdit ? ((pVal->GetStyle() | WS_CHILD | WS_VISIBLE | ES_READONLY) & ~(WS_TABSTOP | WS_GROUP))
	                          : (WS_CHILD | WS_VISIBLE | ES_LEFT | ES_AUTOHSCROLL | ES_READONLY);
	DWORD dwVEx    = bValEdit ? pVal->GetExStyle() : WS_EX_STATICEDGE;

	for (i = 0; i < 2; i++)
	{
		CRect rcL = rcLbl; rcL.OffsetRect(0, nPitch * (i + 1));
		CRect rcV = rcVal; rcV.OffsetRect(0, nPitch * (i + 1));

		CWnd* pNewL = new CWnd();
		pNewL->CreateEx(dwLEx, _T("STATIC"), szTxt[i], dwLStyle, rcL, pDlg, nIdL[i]);
		if (pFontL != NULL) pNewL->SetFont(pFontL);
		arKeep.Add(pNewL);

		CEdit* pNewV = new CEdit();
		pNewV->CreateEx(dwVEx, _T("EDIT"), _T(""), dwVStyle, rcV, pDlg, nIdV[i]);
		if (pFontV != NULL) pNewV->SetFont(pFontV);
		arKeep.Add(pNewV);
	}

}
void CLib::GetColumnName(CStringArray& pArrColName, CString pString)
{
   int nTempS,nTempE;
   CString strSql, strTemp;
   strSql = pString;
   strSql.Replace(_T("\t"), _T(""));
   
   nTempS = strSql.Find(_T("SELECT"));
   nTempE = strSql.Find(_T("FROM"));
   strSql = strSql.Mid(nTempS+6,nTempE-nTempS-6); //조회조건만 남기고 자르기
      
   while (true)
   {
      nTempS = strSql.Find(_T(" AS "));
      if (nTempS < 0)
      {
         break;
      }
      strSql = strSql.Right(strSql.GetLength()-nTempS-4);
      nTempE = strSql.Find(_T(","));
      if (nTempE < 0)
         nTempE = strSql.GetLength();
      strTemp = strSql.Left(nTempE); //조회조건 자르기
      strSql = strSql.Right(strSql.GetLength()-nTempE-1); //자른 조회조건 버리기 남기고 자르기

      strTemp = strTemp.Trim();
      pArrColName.Add(strTemp);//1

   }
}

CString CLib::QuotLikeLR( CString pStr )
{
   CString strTemp = _T("");
   strTemp.Format(_T("%c%%%s%%%c"), '\'', pStr, '\'');
   return strTemp;
}

CString CLib::QuotLikeL( CString pStr )
{
   CString strTemp = _T("");
   strTemp.Format(_T("%c%%%s%c"), '\'', pStr, '\'');
   return strTemp;
}

CString CLib::QuotLikeR( CString pStr )
{
   CString strTemp = _T("");
   strTemp.Format(_T("%c%s%%%c"), '\'', pStr, '\'');
   return strTemp;
}

void CLib::CellMasking( CString& pstrCELL_NO_TO )
{
   if(pstrCELL_NO_TO.GetLength() < 7)
      return;

   pstrCELL_NO_TO.Format(_T("%02s-%03s-%02s"), pstrCELL_NO_TO.Left(2), pstrCELL_NO_TO.Mid(2,3), pstrCELL_NO_TO.Right(2));
}

CString CLib::GetCommonCodeLang( CString pstrSql, int pnLang )
{
   if(pnLang == 0)
   {
      return pstrSql;
   }

   if(pnLang == 1)
   {
      pstrSql.Replace( _T("CCD_NM_KOR"), _T("CCD_NM_ENG") ) ;
      pstrSql.Replace( _T("MSG_KOR"), _T("MSG_ENG") ) ;
      return pstrSql;
   }

   if(pnLang == 2)
   {
      pstrSql.Replace( _T("CCD_NM_KOR"), _T("CCD_NM_HUN") ) ;
      pstrSql.Replace( _T("MSG_KOR"), _T("MSG_HUN") ) ;
      return pstrSql;
   }

   if(pnLang == 3)
   {
      pstrSql.Replace( _T("CCD_NM_KOR"), _T("CCD_NM_CHIN") ) ;
      pstrSql.Replace( _T("MSG_KOR"), _T("MSG_CHIN") ) ;
      return pstrSql;
   }

   return pstrSql;
}

BOOL CLib::BindCombo_SC_NO_MANUAL(CComboBoxWrapper& cbx, CString strCDX_CD, CEcsDoc *pDoc, int nEN_LANG, CString strSC_GRP_NO, CString strSC_NO)
{
   if(pDoc   == NULL)                     return false;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString srtAAAa;
   srtAAAa.Format(_T("%%")); 
   CStringList strList;
   CString strSql;
   CString CRLF = _T("\r\n");
   CString strCCD_CD, strCCD_NM_VALUE;
   int nRowCnt = 0, j=0;
   CString strMessage;
   cbx.ResetContent();

   strSql += CRLF + _T(" SELECT ") + pDoc->NVL + _T("(CCD.CCD_NM_KOR, '') AS CELL_SC_NO ");
   strSql += CRLF + _T("   FROM SC_DATA_LGLS SD LEFT OUTER JOIN COMMON_CODE CCD ");
   strSql += CRLF + _T("                                ON CCD.CDX_CD = 'CELL_SC_NO' ");
   strSql += CRLF + _T("                               AND CCD.CCD_CD = SD.SC_NO ");
   strSql += CRLF + _T("                               AND CCD.WH_TYP LIKE '30%' ");
   strSql += CRLF + _T("  WHERE SD.WH_TYP = ") + CLib::Quot(pDoc->m_WH_TYP);
   strSql += CRLF + _T("    AND SD.SC_GRP_NO = ") + CLib::Quot(strSC_GRP_NO);
   strSql = CLib::GetCommonCodeLang(strSql, (int)pDoc->m_enLang);

   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);
   if(nRowCnt < 0)
   {
      cbx.SetCurSel(0);
      delete pRsw;
      return FALSE;
   }

   pRsw->MoveFirst(); 
   cbx.SetItemDataEx(0, 0);
   cbx.AddString(_T("ALL"));
   for(int i = 0; i < nRowCnt; i++)
   {
      strCCD_NM_VALUE = pRsw->GetItem(_T("CELL_SC_NO"));
      cbx.AddString(strCCD_NM_VALUE);
      cbx.SetItemDataEx(i + 1, strCCD_NM_VALUE);

      pRsw->MoveNext();
   }

   cbx.SetCurSel(0);
   delete pRsw;
   return true;
}

BOOL CLib::BindCombo_RTV_NO(CComboBoxWrapper& cbx, CEcsDoc *pDoc, int nEN_LANG)
{
   if(pDoc   == NULL)                     return FALSE;
   if(pDoc->IsConnectDB() == FALSE) return FALSE;
   CString srtAAAa;
   srtAAAa.Format(_T("%%")); 
   CStringList strList;
   CString strSql;
   CString CRLF = _T("\r\n");
   CString strRTV_NO, strCCD_NM_VALUE;
   int nRowCnt = 0, j=0;
   CString strMessage;
   cbx.ResetContent();

   strSql = CRLF + _T("  SELECT RTV_NO, ") + pDoc->NVL + _T("(CCD.CCD_NM_CHIN, '') AS RTV_NM");
   strSql += CRLF + _T("   FROM RTV_DATA_LGLS RD LEFT OUTER JOIN COMMON_CODE CCD ");
   strSql += CRLF + _T("                                ON CCD.CDX_CD = 'RTV_NO' ");
   strSql += CRLF + _T("                               AND CCD.CCD_CD = RD.RTV_NO ");
   strSql += CRLF + _T("                               AND CCD.WH_TYP LIKE '%") + pDoc->m_WH_TYP + _T("%'");
   strSql += CRLF + _T("  WHERE RD.WH_TYP = ") + CLib::Quot(pDoc->m_WH_TYP);
   strSql = CLib::GetCommonCodeLang(strSql, (int)pDoc->m_enLang);

   _RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
   CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);
   if(nRowCnt < 0)
   {
      cbx.SetCurSel(0);
      delete pRsw;
      return FALSE;
   }

   pRsw->MoveFirst(); 
   //cbx.SetItemDataEx(0, 0);
   //cbx.AddString(_T("ALL"));
   for(int i = 0; i < nRowCnt; i++)
   {
      strCCD_NM_VALUE = pRsw->GetItem(_T("RTV_NM"));
      strRTV_NO = pRsw->GetItem(_T("RTV_NO"));
      cbx.AddString(strCCD_NM_VALUE);
      cbx.SetItemDataEx(i, strRTV_NO);

      pRsw->MoveNext();
   }

   cbx.SetCurSel(0);
   delete pRsw;
   return TRUE;
}

void CLib::RenameColumn(CStringArray& pColArray, int pLang, CStringArray& pColReName)
{
   int nFor = 0;
   TCHAR chrFileName[500];
   GetModuleFileName(NULL, chrFileName, MAX_PATH);
   CString strAppPath = _T("");
   CString strTemp;
   strAppPath.Format(_T("%s"),chrFileName);
   CString strExtension = _T(".ini");

   CString strFullPath = Global.GetConcatPath(strAppPath.Left(strAppPath.ReverseFind('\\')) + _T("\\rc_resource\\column_name\\"), _T("column_name"), strExtension);
   
   for (nFor = 0; nFor < pColArray.GetSize(); nFor++)
   {
      strTemp = CLib::GetIniStringFromPath(strFullPath, pColArray[nFor], pLang);
      
      if (strTemp == _T(""))
      {
         pColReName.Add(pColArray[nFor]);
      }
      else
      {
         pColReName.Add(strTemp);
      }
   }
}

// [LGLS 2026-09-22] 콤보 드롭다운 폭 자동 맞춤 (사용자 지시 - 조회 조건 글자가 잘리던 것).
//   항목마다 실제 글꼴로 폭을 재서 가장 긴 것 + 스크롤바 + 여백으로 SetDroppedWidth 한다.
void CLib::AutoDroppedWidth(CComboBox& cbx, int nExtra)
{
	if (cbx.GetSafeHwnd() == NULL) return;
	CDC* pDC = cbx.GetDC();
	if (pDC == NULL) return;
	CFont* pOld = pDC->SelectObject(cbx.GetFont());
	int nMax = 0;
	for (int i = 0; i < cbx.GetCount(); i++)
	{
		CString strText;
		cbx.GetLBText(i, strText);
		int cx = pDC->GetTextExtent(strText).cx;
		if (cx > nMax) nMax = cx;
	}
	if (pOld != NULL) pDC->SelectObject(pOld);
	cbx.ReleaseDC(pDC);

	int nWidth = nMax + ::GetSystemMetrics(SM_CXVSCROLL) + nExtra;
	CRect rc; cbx.GetWindowRect(&rc);
	if (nWidth < rc.Width()) nWidth = rc.Width();
	cbx.SetDroppedWidth(nWidth);
}

// [LGLS 2026-09-23] 트랙번호 표시 자릿수 (사용자 지시 - ini 로 정하게 해 달라).
//   공통 설정 ECS_OPTION [MENU] TRACK_NO_DIGITS
//     2 = 뒤 2자리만 (기본 · 종전 동작)   3 = 세 자리 그대로   0 = 자르지 않음
int CLib::TrackNoDigits()
{
	int nDigits = OptInt(_T("MENU"), _T("TRACK_NO_DIGITS"), 2);
	return (nDigits < 0) ? 0 : nDigits;
}

// [LGLS 2026-09-29] 화면 배율(%) - 4K 모니터링 TV 대응 (사용자 지시).
//   Ecs.ini [DISPLAY] UI_SCALE 이 0(기본) 이면 화면 높이로 정한다.
//     2160 이상 = 200 / 1800 이상 = 175 / 1600 이상 = 150 / 1300 이상 = 125 / 그 미만 = 100
//   0 이 아니면 그 값을 그대로 쓴다(100~300 으로 막는다).
//   3초마다 다시 읽으므로 ini 를 고치면 곧 반영된다(다시 그리는 시점에).
int CLib::UiScale()
{
	static int   s_nScale = -1;
	static DWORD s_dwTick = 0;
	DWORD dwNow = ::GetTickCount();
	if (s_nScale < 0 || dwNow - s_dwTick >= 3000)
	{
		s_dwTick = dwNow;
		int nIni = ::GetPrivateProfileInt(_T("DISPLAY"), _T("UI_SCALE"), 0, ECS_INI_FILE);
		if (nIni > 0)
		{
			s_nScale = (nIni < 100) ? 100 : ((nIni > 400) ? 400 : nIni);
		}
		else
		{
			// [LGLS 2026-10-01] Windows 배율이 켜져 있으면(100% 초과) 그 값을 따른다 (사용자 지시).
			//   리본과 대화상자는 Windows 가 그 배율로 키우므로, 우리가 그리는 것도 같아야 어긋나지 않는다.
			//   종전에는 화면 높이만 봐서 4K@300% 에서 200 이 되었고, 나머지(300)와 크기가 어긋났다.
			int nDpi = DpiPct();
			if (nDpi > 100)
			{
				s_nScale = nDpi;
			}
			else
			{
				int cy = ::GetSystemMetrics(SM_CYSCREEN);
				if      (cy >= 2160) s_nScale = 200;
				else if (cy >= 1800) s_nScale = 175;
				else if (cy >= 1600) s_nScale = 150;
				else if (cy >= 1300) s_nScale = 125;
				else                 s_nScale = 100;
			}
		}
	}
	return s_nScale;
}

int CLib::UiPx(int nPx100)
{
	return (nPx100 * UiScale() + 50) / 100;
}

// [LGLS 2026-10-01] Windows 화면 배율(%). 프로세스가 도는 동안 바뀌지 않으므로 한 번만 읽는다.
int CLib::DpiPct()
{
	static int s_nPct = 0;
	if (s_nPct <= 0)
	{
		HDC hdc = ::GetDC(NULL);
		int nDpi = (hdc != NULL) ? ::GetDeviceCaps(hdc, LOGPIXELSY) : 96;
		if (hdc != NULL) ::ReleaseDC(NULL, hdc);
		s_nPct = ::MulDiv(nDpi, 100, 96);
		if (s_nPct < 100) s_nPct = 100;
	}
	return s_nPct;
}

int CLib::DpiPx(int nPx100)
{
	return (nPx100 * DpiPct() + 50) / 100;
}

CString CLib::TrimTrackNo(const CString& strNo)
{
	CString strOut = strNo;
	strOut.Trim();
	int nDigits = TrackNoDigits();
	if (nDigits > 0 && strOut.GetLength() > nDigits)
		strOut = strOut.Right(nDigits);
	return strOut;
}

bool CLib::SetBindCombo_DEST_POS_DEF(CComboBoxWrapper& cbx, CEcsDoc *pDoc, LPCTSTR strExcludeMc)
{
	if (pDoc   == NULL)                     
		return false;

    if (pDoc->IsConnectDB() == FALSE) 
		return FALSE;

	CStringList strList;
	CString strSql;
	CString strTRACK_NO, strREMARKS, strMC_NO;
	int nRowCnt = 0, j=0;
	CString strDEST_POS;
	CString strMessage;
	cbx.ResetContent();
	// [LGLS 2026-09-22] 뺄 MC_NO 를 콤마로 여럿 받는다 (사용자 지시 - 수동지시 창 도착지에 입고대가 떴다).
	//   예) 출발지 "126,129"(출고 전용대 제외) / 도착지 "124,130"(입고 전용대 제외). 겸용대 122 는 양쪽에 남는다.
	CString strWhere = _T("");
	if (strExcludeMc != NULL && _tcslen(strExcludeMc) > 0)
	{
		CString strIn, strTok;
		int nPos = 0;
		CString strSrc(strExcludeMc);
		strTok = strSrc.Tokenize(_T(", \t"), nPos);
		while (!strTok.IsEmpty())
		{
			strTok.Trim();
			if (!strTok.IsEmpty())
			{
				if (!strIn.IsEmpty()) strIn += _T(",");
				strIn += _T("'") + strTok + _T("'");
			}
			strTok = strSrc.Tokenize(_T(", \t"), nPos);
		}
		if (!strIn.IsEmpty()) strWhere.Format(_T(" WHERE MC_NO NOT IN (%s) "), (LPCTSTR)strIn);
	}
	strSql.Format(_T("  SELECT TRACK_NO, REMARKS, GROUP_NO, MC_NO FROM DEST_POS_DEF %s ORDER BY GROUP_NO, MC_NO "), (LPCTSTR)strWhere);

	_RecordsetPtr pRsptr = pDoc->GetSelectQryRecordsetPtr_DLG(strSql, nRowCnt, strMessage);
	CRecordSetWrap* pRsw = new CRecordSetWrap(pRsptr);
	
	cbx.SetItemDataEx(0, _T("ALL"));
	cbx.AddString(_T("ALL"));

	pRsw->MoveFirst(); 
	
	for(int i = 1; i <= nRowCnt; i++)
	{
		strTRACK_NO = pRsw->GetItem(_T("MC_NO")) + _T(" (") + pRsw->GetItem(_T("REMARKS")) + _T(")");
		strMC_NO = pRsw->GetItem(_T("MC_NO"));
		cbx.SetItemDataEx(i, strMC_NO);
		cbx.AddString(strTRACK_NO);

		pRsw->MoveNext();
	}
	cbx.SetCurSel(0);
	AutoDroppedWidth(cbx);	// [LGLS 2026-09-22] IMS Station 이 들어간 긴 문구가 잘리지 않게
	delete pRsw;
	return true;
}

// [LGLS 2026-09-11] 차상 적재 여부. 구 ECS 는 이 비트 하나로 색을 켜고 껐다.
//   Backup/ECS Device/Unit/Vehicle.cs OnPalletExistFlag ->
//   Gui/Widget/StackerCraneWidget.cs · RGVWidget.cs 의 파란 사각형.
// [LGLS 2026-09-12] Ecs.ini 핫 리로드용 캐시. CEcsView::CheckIniHotReload() 가 저장을 감지하면 비운다.
static int s_nIniUiTrace     = -1;
void CLib::IniCacheReset() { s_nIniUiTrace = -1; }
int  CLib::IniUiTrace()
{
	if (s_nIniUiTrace < 0) s_nIniUiTrace = ::GetPrivateProfileInt(_T("MENU"), _T("UI_TRACE"), 1, ECS_INI_FILE);
	return s_nIniUiTrace;
}
int  CLib::IniLoadBitGate()
{
	return OptInt(_T("MENU"), _T("LOADBIT_GATE"), 1);
}
// [LGLS 2026-09-22] 설비 동작상태가 DOWN(UCSTATUS 4 / SUBSYSTEM_STATUS 0) 이거나 지상반·기상반이 수동일 때
//   크레인·RGV 컨트롤을 어떤 색으로 칠할지 (사용자 지시로 옵션화).
//   1 = 에러색(빨강, 기본)   0 = 미가동(회색, 2026-09-21 이전 동작)
//   ※ 에러코드(ERR_CODE_RD)가 선 경우는 이 옵션과 무관하게 항상 에러색이다 - 그 판정은 건드리지 않는다.
int  CLib::IniVehDownColor()
{
	return OptInt(_T("MENU"), _T("VEH_DOWN_COLOR"), 1);
}


// [LGLS 2026-09-19] VEH_CLEAR_MODE 는 3 으로 확정 (사용자 지시) - 키와 IniVehClearMode() 삭제.
//   판정은 CScInfo / CRtvInfo::IsVehicleDisplayOff 에 모드 3 동작만 남겼다.

// [LGLS 2026-09-29] 크레인 작업번호·색을 ★지시 시점★ 부터 보일지 (사용자 지시).
//   종전에는 차상(적재) 비트가 서야 번호가 보여서, 작업을 받아 화물을 뜨러 가는
//   동안에는 크레인이 빈 것처럼 보였다. 작업정보 캐시는 25(크레인 지시) 부터
//   그 호기에 작업을 매달므로 그것만으로 그릴 수 있다.
//   공통 설정 ECS_OPTION [MENU] VEH_SHOW_ON_ORDER : 1(기본) 지시부터 표시 / 0 종전(화물을 실어야 표시)
BOOL CLib::IniVehShowOnOrder()
{
	return (OptInt(_T("MENU"), _T("VEH_SHOW_ON_ORDER"), 1) != 0);
}

BOOL CLib::IsVehicleLoaded(CString strSensor)
{
	// [LGLS 2026-09-11] 현장 PLC 가 이 비트를 안 채우면 크레인·RGV 색이 안 뜨므로 끌 수 있게 둔다.
	//   [LGLS 2026-12-04] 공통 설정 ECS_OPTION [MENU] LOADBIT_GATE=0 이면 작업 캐시만 본다.
	if (CLib::IniLoadBitGate() == 0)
		return TRUE;			// 게이트 끔 - 종전 동작

	strSensor.Trim();
	if (strSensor.IsEmpty())
		return TRUE;			// 비트를 못 받으면 판정하지 않는다
	return (strSensor != _T("0"));
}

// [LGLS 2026-09-11] 대화상자가 화면 밖에 뜨지 않게 못 박는다.
//   기준 창이 있는 모니터의 작업 영역(작업 표시줄 제외)을 쓴다.
void CLib::ClampToWorkArea(CWnd* pRef, CRect& rcPos, int nWidth, int nHeight)
{
	CRect rcWork(0, 0, 0, 0);
	HWND hRef = (pRef != NULL) ? pRef->GetSafeHwnd() : NULL;
	HMONITOR hMon = ::MonitorFromWindow(hRef, MONITOR_DEFAULTTOPRIMARY);
	MONITORINFO mi;
	memset(&mi, 0, sizeof(mi));
	mi.cbSize = sizeof(mi);
	if (hMon != NULL && ::GetMonitorInfo(hMon, &mi))
		rcWork = mi.rcWork;
	else if (!::SystemParametersInfo(SPI_GETWORKAREA, 0, &rcWork, 0))
		return;						// 알 수 없으면 건드리지 않는다

	if (rcWork.Width() <= 0 || rcWork.Height() <= 0)
		return;

	// 오른쪽/아래로 넘치면 끌어당기고, 그래도 왼쪽/위로 나가면 모서리에 맞춘다.
	//   (대화상자가 화면보다 크면 좌상단을 맞춰 제목줄이라도 보이게 한다)
	if (rcPos.left + nWidth  > rcWork.right)  rcPos.left = rcWork.right  - nWidth;
	if (rcPos.top  + nHeight > rcWork.bottom) rcPos.top  = rcWork.bottom - nHeight;
	if (rcPos.left < rcWork.left) rcPos.left = rcWork.left;
	if (rcPos.top  < rcWork.top)  rcPos.top  = rcWork.top;
}

// [LGLS 2026-09-11] 화면 조작 단계 기록. 파일에만 남기고 모달은 띄우지 않는다.
//   Ecs.ini [MENU] UI_TRACE=0 으로 끌 수 있다(기본 1). Ecs.ini 저장 시 자동 반영(09-12).
void CLib::UiLog(LPCTSTR lpszFmt, ...)
{
	// [LGLS 2026-09-12] 캐시(IniUiTrace) - Ecs.ini 저장이 감지되면 자동으로 다시 읽는다(재기동 불필요).
	if (CLib::IniUiTrace() == 0)
		return;

	try
	{
		CString strMsg;
		va_list args;
		va_start(args, lpszFmt);
		strMsg.FormatV(lpszFmt, args);
		va_end(args);

		CString strDir = g_strEcsPath + _T("\\LOG");
		::CreateDirectory(strDir, NULL);
		CTime tm = CTime::GetCurrentTime();
		CString strPath;
		strPath.Format(_T("%s\\ECS_UI_%s.log"), (LPCTSTR)strDir,
			(LPCTSTR)tm.Format(_T("%Y%m%d")));

		// 한 줄에 밀리초까지 남긴다 - 어느 단계에서 시간이 갔는지 봐야 한다.
		SYSTEMTIME st;
		::GetLocalTime(&st);
		CString strLine;
		// [LGLS 2026-09-12] 시각 부분만 서식을 쓰고 본문은 이어 붙인다.
		strLine.Format(_T("[%02d:%02d:%02d.%03d] "), st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
		strLine += strMsg;
		strLine += _T("\r\n");

		// [LGLS 2026-09-12] ★한글이 잘리던 원인★ 이 프로그램은 유니코드 빌드라 CStdioFile::WriteString(typeText) 이
		//   fputws 를 거치는데, CRT 로캘이 "C" 여서 한글에서 변환이 실패해 그 줄의 나머지(줄바꿈까지)가 사라졌다
		//   ("[SC] " 뒤 잘림, 리본 툴팁 견본 잘림). CP949(ANSI) 바이트로 바꿔 이진 모드로 직접 쓴다.
		CStringA strAnsi(strLine);
		CFile f;
		if (f.Open(strPath, CFile::modeCreate | CFile::modeNoTruncate | CFile::modeWrite | CFile::shareDenyNone | CFile::typeBinary))
		{
			f.SeekToEnd();
			f.Write((LPCSTR)strAnsi, strAnsi.GetLength());
			f.Close();
		}
	}
	catch (CFileException* pe) { pe->Delete(); }
	catch (...) { }
}

// [LGLS 2026-09-11] 실행 환경 1회 기록. dwmapi 는 동적으로 불러 XP/구 서버에서도 링크가 깨지지 않게.
void CLib::UiEnvLog()
{
	static BOOL s_bDone = FALSE;
	if (s_bDone) return;
	s_bDone = TRUE;

	int nDwm = -1;
	HMODULE hDwm = ::LoadLibrary(_T("dwmapi.dll"));
	if (hDwm != NULL)
	{
		typedef HRESULT (WINAPI *PFN_DWMICE)(BOOL*);
		PFN_DWMICE pfn = (PFN_DWMICE)::GetProcAddress(hDwm, "DwmIsCompositionEnabled");
		BOOL bOn = FALSE;
		if (pfn != NULL && SUCCEEDED(pfn(&bOn))) nDwm = bOn ? 1 : 0;
		::FreeLibrary(hDwm);
	}

	// GetVersionEx 는 매니페스트 없는 앱에서 8.1+ 를 6.2 로 돌려주므로 RtlGetVersion 을 쓴다.
	DWORD dwMaj = 0, dwMin = 0, dwBld = 0;
	HMODULE hNt = ::GetModuleHandle(_T("ntdll.dll"));
	if (hNt != NULL)
	{
		typedef LONG (WINAPI *PFN_RTLGV)(OSVERSIONINFOEXW*);
		PFN_RTLGV pfn = (PFN_RTLGV)::GetProcAddress(hNt, "RtlGetVersion");
		OSVERSIONINFOEXW vi; ::ZeroMemory(&vi, sizeof(vi)); vi.dwOSVersionInfoSize = sizeof(vi);
		if (pfn != NULL && pfn(&vi) == 0) { dwMaj = vi.dwMajorVersion; dwMin = vi.dwMinorVersion; dwBld = vi.dwBuildNumber; }
	}

	HDC hdc = ::GetDC(NULL);
	int nDpi = (hdc != NULL) ? ::GetDeviceCaps(hdc, LOGPIXELSX) : 0;
	if (hdc != NULL) ::ReleaseDC(NULL, hdc);

	UiLog(_T("[ENV] os=%u.%u.%u dwm=%d dpi=%d screen=%dx%d cycaption=%d cyframe=%d cxframe=%d padded=%d"),
		(unsigned)dwMaj, (unsigned)dwMin, (unsigned)dwBld, nDwm, nDpi,
		::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN),
		::GetSystemMetrics(SM_CYCAPTION), ::GetSystemMetrics(SM_CYFRAME), ::GetSystemMetrics(SM_CXFRAME),
		::GetSystemMetrics(92 /*SM_CXPADDEDBORDER*/));
}
