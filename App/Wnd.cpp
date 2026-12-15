//
// へなちょこウインドウクラス
//
#include "Base/DebugOut.h"
#include "Wnd.h"
#include "Win11Theme.h"
#include <string.h>

// Main frame has its own WM_CREATE/WM_DPICHANGED/WM_SETTINGCHANGE handling in CMainFrame.
static bool IsMainFrameWindow( HWND hWnd )
{
	char	szClass[64] = { 0 };
	if( !::GetClassNameA( hWnd, szClass, sizeof(szClass) ) )
		return	false;
	return	::strcmp( szClass, "VirtuaNESwndclass" ) == 0;
}

// Instance
CWndList	WndList;

list<CWnd*>	CWndList::m_WndPtrList;

// 泥臭い…
CWndList::CWndList()
{
//	m_WndPtrList.clear();
}

CWndList::~CWndList()
{
//	if( !m_WndPtrList.empty() )
//		m_WndPtrList.clear();
}

void	CWndList::Add( CWnd* pWnd )
{
	m_WndPtrList.push_back( pWnd );
}

void	CWndList::Del( CWnd* pWnd )
{
	for( list<CWnd*>::iterator it=m_WndPtrList.begin(); it!=m_WndPtrList.end(); ) {
		if( *it == pWnd ) {
			m_WndPtrList.erase(it);
			break;
		} else {
			++it;
		}
	}
}

BOOL	CWndList::IsDialogMessage( LPMSG msg )
{
	if( m_WndPtrList.empty() )
		return	FALSE;

	list<CWnd*>::iterator it=m_WndPtrList.begin();
	while( it != m_WndPtrList.end() ) {
		if( ::IsDialogMessage( (*it)->m_hWnd, msg ) )
			return	TRUE;
		++it;
	}

	return	FALSE;
}

CWnd::CWnd()
{
	m_hWnd = NULL;
	m_hMenu = NULL;
}

CWnd::~CWnd()
{
}

void	CWnd::SetThis()
{
	// Dispatch出来るようにCWnd*を埋め込む
	if( m_hWnd ) {
		::SetWindowLongPtr( m_hWnd, GWLP_USERDATA, (LONG_PTR)this );
	}
}

LRESULT	CALLBACK CWnd::g_WndProc( HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam )
{
	// ウインドウが開く前にこっそり処理する
	if( msg == WM_CREATE ) {
		LPCREATESTRUCT	lpcs = (LPCREATESTRUCT)lParam;
		CWnd* pWnd = (CWnd*)::GetWindowLongPtr( hWnd, GWLP_USERDATA );
		if( !pWnd ) {
			// CWnd* thisを埋め込む
			::SetWindowLongPtr( hWnd, GWLP_USERDATA, (LONG_PTR)lpcs->lpCreateParams );
			// 自分のウインドウハンドル
			pWnd = (CWnd*)lpcs->lpCreateParams;
			pWnd->m_hWnd = hWnd;
		}
		// Win11: theme for modeless viewer windows (PatternView etc.)
		// Main frame is themed by CMainFrame::OnCreate.
		if( !IsMainFrameWindow(hWnd) )
			Win11Theme::ApplyWindowTheme(hWnd, false);
	}
	if( msg == WM_DPICHANGED && !IsMainFrameWindow(hWnd) ) {
		RECT* prc = (RECT*)lParam;
		if( prc )
			::SetWindowPos(hWnd, nullptr, prc->left, prc->top, prc->right-prc->left, prc->bottom-prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
		Win11Theme::ApplyWindowTheme(hWnd, false);
	}
	if( msg == WM_SETTINGCHANGE && !IsMainFrameWindow(hWnd) ) {
		if( Win11Theme::IsImmersiveColorSetChange(hWnd, lParam) )
			Win11Theme::ApplyWindowTheme(hWnd, false);
	}
	// CWnd* thisを埋め込んである
	CWnd* pWnd = (CWnd*)::GetWindowLongPtr( hWnd, GWLP_USERDATA );

	if( pWnd ) {
		return	pWnd->DispatchWnd( hWnd, msg, wParam, lParam );
	} else {
		return	::DefWindowProc(  hWnd, msg, wParam, lParam );
	}
}

INT_PTR	CALLBACK CWnd::g_DlgProc( HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam )
{
	// ディスパッチ前にこっそり処理する
	if( msg == WM_INITDIALOG ) {
		// Dispatch出来るようにCWnd*を埋め込む(モーダルは必ずDialogBoxParamで起動する事)
		// CWnd* thisを埋め込んであるが，モーダルでは入っていない
		CWnd* pWnd = (CWnd*)::GetWindowLongPtr( hWnd, GWLP_USERDATA );

		if( !pWnd ) {
			::SetWindowLongPtr( hWnd, GWLP_USERDATA, (LONG_PTR)lParam );
			pWnd = (CWnd*)lParam;
		}
		// 自分のウインドウハンドル
		pWnd->m_hWnd = hWnd;

		// ダイアログを中央に移動する:)
		HWND hWndParent = ::GetParent( hWnd );
		if( hWndParent ) {
			RECT	rcParent, rc;
			::GetWindowRect( hWndParent, &rcParent );
			::GetWindowRect( hWnd, &rc );
			INT x = rcParent.left+(rcParent.right-rcParent.left)/2-(rc.right-rc.left)/2;
			INT y = rcParent.top +(rcParent.bottom-rcParent.top)/2-(rc.bottom-rc.top)/2;
//			DEBUGOUT( "X=%d  Y=%d\n", x, y );
			::SetWindowPos( hWnd, NULL, x, y, -1, -1, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE );
		}
		// Win11: apply Mica/DarkMode/Explorer theme (font stays in vlp template: Microsoft YaHei UI 9pt / Segoe UI 9pt for max clarity)
		Win11Theme::ApplyWindowTheme(hWnd, false);
	}
	if( msg == WM_DPICHANGED ) {
		RECT* prc = (RECT*)lParam;
		::SetWindowPos(hWnd, nullptr, prc->left, prc->top, prc->right-prc->left, prc->bottom-prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
		Win11Theme::ApplyWindowTheme(hWnd, false);
		return TRUE;
	}
	if( msg == WM_SETTINGCHANGE && Win11Theme::IsImmersiveColorSetChange(hWnd, lParam) ) {
		Win11Theme::ApplyWindowTheme(hWnd, false);
		::InvalidateRect(hWnd, nullptr, TRUE);
	}

	// CWnd* thisを埋め込んである
	CWnd* pWnd = (CWnd*)::GetWindowLongPtr( hWnd, GWLP_USERDATA );

	if( pWnd ) {
		return	pWnd->DispatchDlg( hWnd, msg, wParam, lParam );
	} else {
		return	FALSE;
	}
}

