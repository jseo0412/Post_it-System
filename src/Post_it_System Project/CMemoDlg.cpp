#include "pch.h"
#include "CMemoDlg.h"

BEGIN_MESSAGE_MAP(CMemoDlg, CDialogEx)
    // 창 닫기 메시지가 오면 OnClose()를 실행한다.
    ON_WM_CLOSE()
    ON_BN_CLICKED(IDC_BUTTON_MEMO_MENU, &CMemoDlg::OnBnClickedButtonMemoMenu)
    ON_WM_CTLCOLOR()
    ON_WM_GETMINMAXINFO()
END_MESSAGE_MAP()

CMemoDlg::CMemoDlg(CWnd* pParent)
    : CDialogEx(IDD_MEMO_DIALOG, pParent)
{
    // 리소스 뷰에서 만든 IDD_MEMO_DIALOG를 이 클래스에 연결한다.
}

void CMemoDlg::OnOK()
{
    // 기본 확인 동작으로 메모 창이 닫히지 않도록 비워 둔다.
    // 입력 칸의 줄바꿈은 '여러 줄'과 '반환 허용' 속성이 처리한다.
}

MemoData CMemoDlg::ReadMemo() const
{
    CString text;
    GetDlgItemText(IDC_EDIT_MEMO, text);

    CRect bounds;
    GetWindowRect(&bounds);
    return { text, m_memoColor, bounds.TopLeft() };
}

void CMemoDlg::OnCancel()
{
    const MemoData data = ReadMemo();
    CString trimmed = data.text;
    trimmed.Trim();

    // 새 메모는 내용이 있을 때만 등록한다.
    // 기존 메모는 내용을 비운 경우에도 수정 사항을 반영한다.
    if (m_memoIndex >= 0 || !trimmed.IsEmpty())
    {
        CWnd* listWindow = GetOwner();

        // 0은 새 메모, 1부터는 기존 메모 번호 + 1이다.
        const WPARAM memoNumber = static_cast<WPARAM>(m_memoIndex + 1);

        if (listWindow == nullptr ||
            listWindow->SendMessage(WM_MEMO_COMMITTED, memoNumber,
                reinterpret_cast<LPARAM>(&data)) == 0)
        {
            AfxMessageBox(_T("메모를 목록에 반영하지 못했습니다."));
            return;
        }
    }

    DestroyWindow();
}
void CMemoDlg::OnClose()
{
    // X를 눌렀을 때 메모 내용을 목록에 반영하고 창을 닫는다.
    OnCancel();
}

void CMemoDlg::OnBnClickedButtonMemoMenu()
{
    constexpr UINT menuColorFirst = 40100;
    constexpr UINT menuList = 40002;
    constexpr UINT menuDelete = 40003;

    CWnd* button = GetDlgItem(IDC_BUTTON_MEMO_MENU);
    if (button == nullptr)
        return;

    CMenu menu;
    if (!menu.CreatePopupMenu())
        return;

    const COLORREF colors[] = {
    RGB(255, 246, 175), // 노랑
    RGB(255, 215, 234), // 분홍
    RGB(216, 233, 255), // 파랑
    RGB(220, 246, 219), // 초록
    RGB(234, 220, 252), // 연보라
    RGB(255, 222, 192), // 살구
    RGB(232, 234, 237)  // 연회색
    };

    const LPCTSTR colorNames[] = {
        _T("노랑"), _T("분홍"), _T("파랑"), _T("초록"),
        _T("연보라"), _T("살구"), _T("연회색")
    };

    CMenu colorMenu;
    if (!colorMenu.CreatePopupMenu())
        return;

    for (UINT i = 0; i < _countof(colors); ++i)
        colorMenu.AppendMenu(MF_STRING, menuColorFirst + i, colorNames[i]);

    if (!menu.AppendMenu(MF_POPUP,
        reinterpret_cast<UINT_PTR>(colorMenu.GetSafeHmenu()),
        _T("배경색 변경")))
    {
        return;
    }

    colorMenu.Detach(); // 위쪽 메뉴가 색상 하위 메뉴도 함께 관리한다.
    menu.AppendMenu(MF_STRING, menuList, _T("메모 목록"));
    menu.AppendMenu(MF_SEPARATOR);
    menu.AppendMenu(MF_STRING, menuDelete, _T("메모 삭제"));

    // ··· 버튼 바로 아래에 메뉴를 띄운다.
    CRect buttonRect;
    button->GetWindowRect(&buttonRect);

    const UINT selected = ::TrackPopupMenu(
        menu.GetSafeHmenu(),
        TPM_RIGHTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_NONOTIFY,
        buttonRect.right, buttonRect.bottom, 0, GetSafeHwnd(), nullptr);

    // 색상 항목을 골랐으면 현재 메모 한 개에만 적용한다.
    if (selected >= menuColorFirst &&
        selected < menuColorFirst + _countof(colors))
    {
        ApplyMemoColor(colors[selected - menuColorFirst]);
        return;
    }

    if (selected == menuList)
    {
        // 기존에 만든 메모 반영 및 닫기 동작을 사용한다.
        OnCancel();
    } else if (selected == menuDelete)
    {
        // 아니요가 기본 선택이다. 삭제에 동의했을 때만 진행한다.
        if (AfxMessageBox(_T("이 메모를 삭제하시겠습니까?"),
            MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        {
            return;
        }

        // 기존 메모라면 목록 창에 해당 줄의 삭제를 요청한다.
        if (m_memoIndex >= 0)
        {
            CWnd* listWindow = GetOwner();

            if (listWindow == nullptr ||
                listWindow->SendMessage(WM_MEMO_DELETED,
                    static_cast<WPARAM>(m_memoIndex), 0) == 0)
            {
                AfxMessageBox(_T("메모를 삭제하지 못했습니다."));
                return;
            }
        }

        // OnCancel()을 부르면 메모가 다시 목록에 반영되므로 바로 닫는다.
        DestroyWindow();
    }
}

HBRUSH CMemoDlg::OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor)
{
    // 메모 입력 칸을 그릴 때 선택한 색을 적용한다.
    if (nCtlColor == CTLCOLOR_EDIT &&
        pWnd->GetDlgCtrlID() == IDC_EDIT_MEMO &&
        m_memoBrush.GetSafeHandle() != nullptr)
    {
        pDC->SetBkColor(m_memoColor);
        return static_cast<HBRUSH>(m_memoBrush.GetSafeHandle());
    }

    return CDialogEx::OnCtlColor(pDC, pWnd, nCtlColor);
}

void CMemoDlg::ApplyMemoColor(COLORREF color)
{
    CBrush brush;
    if (!brush.CreateSolidBrush(color))
        return;

    m_memoBrush.DeleteObject();
    m_memoBrush.Attach(brush.Detach());
    m_memoColor = color;

    // 글을 쓰는 영역만 다시 칠한다.
    if (CWnd* edit = GetDlgItem(IDC_EDIT_MEMO))
        edit->Invalidate(TRUE);
}

BOOL CMemoDlg::OnInitDialog()
{
    const BOOL result = CDialogEx::OnInitDialog();

    // 처음 크기보다 작아져도 입력 칸과 버튼을 다시 배치한다.
    if (CMFCDynamicLayout* layout = GetDynamicLayout())
        layout->SetMinSize(CSize(0, 0));

    return result;
}

void CMemoDlg::OnGetMinMaxInfo(MINMAXINFO* info)
{
    CDialogEx::OnGetMinMaxInfo(info);

    // 입력 영역과 ··· 버튼이 들어갈 최소 내부 크기
    CRect minimum(0, 0, 92, 64);
    CRect client, window;

    if (!::MapDialogRect(GetSafeHwnd(), &minimum) ||
        !::GetClientRect(GetSafeHwnd(), &client) ||
        !::GetWindowRect(GetSafeHwnd(), &window))
        return;

    // 내부 크기에 제목 표시줄과 테두리 크기를 더한다.
    const int width = minimum.Width() + window.Width() - client.Width();
    const int height = minimum.Height() + window.Height() - client.Height();

    if (info->ptMinTrackSize.x < width)
        info->ptMinTrackSize.x = width;
    if (info->ptMinTrackSize.y < height)
        info->ptMinTrackSize.y = height;
}