#include "pch.h"
#include "framework.h"
#include "Post_it_System Project.h"
#include "Post_it_System ProjectDlg.h"
#include <utility>  // std::move를 사용하기 위해 포함
#include <afxlayout.h>
#include <commctrl.h>
#include <atltime.h>

#pragma comment(lib, "Comctl32.lib")

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    constexpr DWORD memoFileVersion = 2;
    constexpr int maximumMemoCount = 1000;

    int AskToSaveBeforeExit(HWND owner)
    {
        const TASKDIALOG_BUTTON buttons[] = {
            { IDYES, L"저장" },
            { IDNO, L"저장 안 함" },
            { IDCANCEL, L"취소" }
        };

        TASKDIALOGCONFIG dialog = {};
        dialog.cbSize = sizeof(dialog);
        dialog.hwndParent = owner;
        dialog.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
        dialog.pszWindowTitle = L"포스트잇 메모장";
        dialog.pszMainInstruction = L"변경한 메모를 저장할까요?";
        dialog.pszContent = L"저장 안 함을 선택하면 마지막 저장 이후의 변경 사항이 사라집니다.";
        dialog.cButtons = _countof(buttons);
        dialog.pButtons = buttons;
        dialog.nDefaultButton = IDCANCEL;

        int selected = IDCANCEL;
        if (SUCCEEDED(::TaskDialogIndirect(&dialog, &selected, nullptr, nullptr)))
            return selected;

        return ::MessageBoxW(owner,
            L"변경한 메모를 저장할까요?\n\n예: 저장\n아니요: 저장 안 함\n취소: 편집 계속",
            L"포스트잇 메모장", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3);

    }

    void UpdateMemoTimestamp(MemoData& memo, const MemoData* previous)
    {
        // 읽기만 했거나 위치만 바꿨으면 기존 시간을 유지한다.
        if (previous && memo.text == previous->text &&
            memo.color == previous->color)
        {
            memo.savedAt = previous->savedAt;
        }
        else
        {
            memo.savedAt = CTime::GetCurrentTime().GetTime();
        }
    }

    CString MemoTimeLabel(LONGLONG savedAt)
    {
        if (savedAt <= 0)
            return CString();

        const CTime saved(savedAt);
        const CTime now = CTime::GetCurrentTime();
        struct tm date = {};
        struct tm today = {};
        if (!saved.GetLocalTm(&date) || !now.GetLocalTm(&today))
            return CString();

        CString label;
        if (date.tm_year == today.tm_year && date.tm_yday == today.tm_yday)
        {
            const int hour = date.tm_hour % 12;
            label.Format(_T("%s %d:%02d"),
                date.tm_hour < 12 ? _T("오전") : _T("오후"),
                hour == 0 ? 12 : hour, date.tm_min);
        }
        else
        {
            label.Format(_T("%d월 %d일"), date.tm_mon + 1, date.tm_mday);
        }
        return label;
    }

    CString MemoFilePath()
    {
        // 현재 Windows 사용자의 로컬 데이터 폴더에 저장한다.
        TCHAR folder[MAX_PATH];
        const DWORD length = ::GetEnvironmentVariable(
            _T("LOCALAPPDATA"), folder, _countof(folder));

        if (length == 0 || length >= _countof(folder))
            return CString();

        return CString(folder) + _T("\\PostitSystemMemos.dat");
    }

    CString MemoPreview(CString text)
    {
        // 목록에는 첫 줄만 표시하고 전체 내용은 따로 보관한다.
        text.Trim();

        const int end = text.FindOneOf(_T("\r\n"));
        if (end >= 0)
            text = text.Left(end);

        if (text.IsEmpty())
            text = _T("(빈 메모)");

        return text;
    }
}

// 시스템 메뉴의 '정보...'를 누르면 열리는 기본 대화 상자
class CAboutDlg : public CDialogEx
{
public:
    CAboutDlg() : CDialogEx(IDD_ABOUTBOX)
    {
    }
};

BEGIN_MESSAGE_MAP(CPostitSystemProjectDlg, CDialogEx)
    ON_WM_SYSCOMMAND()
    ON_WM_PAINT()
    ON_WM_DRAWITEM()
    ON_WM_QUERYDRAGICON()
    ON_WM_GETMINMAXINFO()
    ON_WM_CLOSE()

    // 버튼 ID와 클릭했을 때 실행할 함수를 연결한다.
    ON_BN_CLICKED(IDC_BUTTON_NEW_MEMO,
        &CPostitSystemProjectDlg::OnBnClickedButtonNewMemo)
    ON_MESSAGE(WM_MEMO_COMMITTED, &CPostitSystemProjectDlg::OnMemoCommitted)
    ON_MESSAGE(WM_MEMO_DELETED, &CPostitSystemProjectDlg::OnMemoDeleted)
    ON_LBN_DBLCLK(IDC_LIST_MEMOS, &CPostitSystemProjectDlg::OnMemoListDoubleClick)
    ON_BN_CLICKED(IDC_BUTTON_DELETE_SELECTED, &CPostitSystemProjectDlg::OnBnClickedButtonDeleteSelected)
END_MESSAGE_MAP()

CPostitSystemProjectDlg::CPostitSystemProjectDlg(CWnd* pParent)
    : CDialogEx(IDD_POST_IT_SYSTEM_PROJECT_DIALOG, pParent)
{
    // 프로그램의 기본 아이콘을 불러온다.
    m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
}

BOOL CPostitSystemProjectDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    // 처음 창 크기보다 작아져도 목록 크기를 다시 계산한다.
    if (CMFCDynamicLayout* layout = GetDynamicLayout())
    {
        layout->SetMinSize(CSize(100, 100));
    }

    // 목록 창의 시스템 메뉴에 '정보...' 항목을 추가한다.
    CMenu* systemMenu = GetSystemMenu(FALSE);
    if (systemMenu != nullptr)
    {
        CString aboutText;
        if (aboutText.LoadString(IDS_ABOUTBOX) && !aboutText.IsEmpty())
        {
            systemMenu->AppendMenu(MF_SEPARATOR);
            systemMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, aboutText);
        }
    }

    SetIcon(m_hIcon, TRUE);   // 큰 아이콘
    SetIcon(m_hIcon, FALSE);  // 작은 아이콘
    if (CWnd* list = GetDlgItem(IDC_LIST_MEMOS))
    {
        const UINT dpi = ::GetDpiForWindow(list->GetSafeHwnd());
        list->SendMessage(LB_SETITEMHEIGHT, 0, MulDiv(56, dpi, 96));
    }

    LoadMemos();

    // 여기서는 목록 창만 초기화한다.
    // 메모 창은 아래의 + 새 메모 버튼 함수에서 만든다.
    return TRUE;
}

void CPostitSystemProjectDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
    // '정보...'를 선택한 경우 정보 창을 보여 준다.
    if ((nID & 0xFFF0) == IDM_ABOUTBOX)
    {
        CAboutDlg about;
        about.DoModal();
        return;
    }

    CDialogEx::OnSysCommand(nID, lParam);
}

void CPostitSystemProjectDlg::OnPaint()
{
    // 평소에는 MFC의 기본 그리기 동작을 사용한다.
    if (!IsIconic())
    {
        CDialogEx::OnPaint();
        return;
    }

    // 최소화된 상태에서는 창 가운데에 아이콘을 그린다.
    CPaintDC dc(this);
    SendMessage(WM_ICONERASEBKGND,
        reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

    CRect rect;
    GetClientRect(&rect);

    const int x = (rect.Width() - GetSystemMetrics(SM_CXICON) + 1) / 2;
    const int y = (rect.Height() - GetSystemMetrics(SM_CYICON) + 1) / 2;

    dc.DrawIcon(x, y, m_hIcon);
}

HCURSOR CPostitSystemProjectDlg::OnQueryDragIcon()
{
    return reinterpret_cast<HCURSOR>(m_hIcon);
}

void CPostitSystemProjectDlg::OnBnClickedButtonNewMemo()
{
    OpenMemo(-1);  // 내용이 비어 있는 새 메모
}

void CPostitSystemProjectDlg::OnMemoListDoubleClick()
{
    CWnd* list = GetDlgItem(IDC_LIST_MEMOS);
    if (list == nullptr)
        return;

    // 현재 선택한 목록 줄의 번호를 가져온다.
    const LRESULT selected = list->SendMessage(LB_GETCURSEL);

    if (selected != LB_ERR)
        OpenMemo(static_cast<int>(selected));
}

void CPostitSystemProjectDlg::OpenMemo(int memoIndex)
{
    // 이미 닫혀 있는 편집 창 객체를 정리한다.
    m_memoWindows.remove_if([](const std::unique_ptr<CMemoDlg>& memo)
        {
            return memo->GetSafeHwnd() == nullptr;
        });

    if (memoIndex >= 0)
    {
        if (static_cast<size_t>(memoIndex) >= m_memos.size())
            return;

        // 같은 메모가 이미 열려 있으면 그 창을 앞으로 가져온다.
        for (const auto& memo : m_memoWindows)
        {
            if (memo->GetMemoIndex() == memoIndex)
            {
                memo->SetForegroundWindow();
                return;
            }
        }
    }

    auto memo = std::make_unique<CMemoDlg>(this);
    memo->SetMemoIndex(memoIndex);

    if (!memo->Create(IDD_MEMO_DIALOG, this))
    {
        AfxMessageBox(_T("메모 창을 열지 못했습니다."));
        return;
    }

    if (memoIndex >= 0)
    {
        // 목록에서 연 메모는 이전 내용, 색, 위치를 복원한다.
        const MemoData& data = m_memos[memoIndex];
        memo->SetDlgItemText(IDC_EDIT_MEMO, data.text);
        memo->ApplyMemoColor(data.color);
        // 저장된 위치에 창을 놓았을 때의 영역을 구한다.
        CRect bounds;
        memo->GetWindowRect(&bounds);
        bounds.MoveToXY(data.position.x, data.position.y);

        const HMONITOR monitor = ::MonitorFromRect(&bounds, MONITOR_DEFAULTTONEAREST);
        MONITORINFO monitorInfo = {};
        monitorInfo.cbSize = sizeof(monitorInfo);

        if (monitor != nullptr && ::GetMonitorInfo(monitor, &monitorInfo))
        {
            const RECT& work = monitorInfo.rcWork;
            int x = bounds.left;
            int y = bounds.top;

            if (bounds.right > work.right)
                x = work.right - bounds.Width();
            if (bounds.bottom > work.bottom)
                y = work.bottom - bounds.Height();
            if (x < work.left)
                x = work.left;
            if (y < work.top)
                y = work.top;

            bounds.MoveToXY(x, y);
        }

        memo->SetWindowPos(nullptr, data.position.x, data.position.y,
            0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    else
    {
        // 새 메모는 열린 창과 조금씩 어긋나게 배치한다.
        CRect bounds;
        memo->GetWindowRect(&bounds);
        const int offset = static_cast<int>(m_memoWindows.size() % 6) * 24;
        memo->SetWindowPos(nullptr, bounds.left + offset, bounds.top + offset,
            0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    memo->ShowWindow(SW_SHOW);

    if (CWnd* edit = memo->GetDlgItem(IDC_EDIT_MEMO))
        edit->SetFocus();

    m_memoWindows.push_back(std::move(memo));
}

LRESULT CPostitSystemProjectDlg::OnMemoCommitted(
    WPARAM memoNumber, LPARAM lParam)
{
    MemoData data = *reinterpret_cast<const MemoData*>(lParam);

    CWnd* list = GetDlgItem(IDC_LIST_MEMOS);
    CWnd* emptyMessage = GetDlgItem(IDC_EMPTY_MESSAGE);
    if (list == nullptr || emptyMessage == nullptr)
        return 0;

    // 목록에 표시할 첫 줄을 만든다.
    const CString preview = MemoPreview(data.text);

    const LPARAM previewText =
        reinterpret_cast<LPARAM>(preview.GetString());

    if (memoNumber == 0)
    {
        // 새 메모라면 목록 맨 아래에 추가한다.
        const LRESULT row = list->SendMessage(LB_ADDSTRING, 0, previewText);
        if (row == LB_ERR || row == LB_ERRSPACE)
            return 0;

        UpdateMemoTimestamp(data, nullptr);
        m_memos.push_back(data);
    }
    else
    {
        // 기존 메모라면 같은 줄의 미리보기와 전체 내용을 갱신한다.
        const size_t index = static_cast<size_t>(memoNumber - 1);
        if (index >= m_memos.size())
            return 0;

        const LRESULT row =
            list->SendMessage(LB_INSERTSTRING, static_cast<WPARAM>(index),
                previewText);

        if (row == LB_ERR || row == LB_ERRSPACE)
            return 0;

        // 새 미리보기가 같은 위치에 들어가면, 이전 줄은 한 칸 아래로 밀린다.
        list->SendMessage(LB_DELETESTRING, static_cast<WPARAM>(index + 1));
        list->SendMessage(LB_SETCURSEL, static_cast<WPARAM>(index));
        UpdateMemoTimestamp(data, &m_memos[index]);
        m_memos[index] = data;
    }

    emptyMessage->ShowWindow(SW_HIDE);
    list->ShowWindow(SW_SHOW);
    list->Invalidate(FALSE);

    if (!SaveMemos())
        AfxMessageBox(_T("메모를 파일에 저장하지 못했습니다."));

    return 1;
}
LRESULT CPostitSystemProjectDlg::OnMemoDeleted(WPARAM wParam, LPARAM)
{
    CWnd* list = GetDlgItem(IDC_LIST_MEMOS);
    CWnd* emptyMessage = GetDlgItem(IDC_EMPTY_MESSAGE);

    if (list == nullptr || emptyMessage == nullptr ||
        wParam >= m_memos.size())
        return 0;

    const int index = static_cast<int>(wParam);

    // 화면의 목록과 메모 원문에서 같은 항목을 지운다.
    if (list->SendMessage(LB_DELETESTRING, wParam, 0) == LB_ERR)
        return 0;

    m_memos.erase(m_memos.begin() + index);

    // 지운 줄 아래의 메모는 한 칸씩 올라오므로,
    // 이미 열려 있는 편집 창의 줄 번호도 맞춰 준다.
    for (const auto& memo : m_memoWindows)
    {
        if (memo->GetSafeHwnd() && memo->GetMemoIndex() > index)
            memo->SetMemoIndex(memo->GetMemoIndex() - 1);
    }

    // 마지막 메모가 지워졌다면 처음의 안내 문구를 보여준다.
    if (m_memos.empty())
    {
        list->ShowWindow(SW_HIDE);
        emptyMessage->ShowWindow(SW_SHOW);
    }

    list->Invalidate(FALSE);

    if (!SaveMemos())
        AfxMessageBox(_T("메모를 파일에 저장하지 못했습니다."));

    return 1;
}
void CPostitSystemProjectDlg::OnBnClickedButtonDeleteSelected()
{
    // TODO: 여기에 컨트롤 알림 처리기 코드를 추가합니다.
    CWnd* list = GetDlgItem(IDC_LIST_MEMOS);
    if (list == nullptr)
        return;

    // 목록에서 파란색으로 선택된 줄 번호를 가져온다.
    const LRESULT selected = list->SendMessage(LB_GETCURSEL);

    if (selected == LB_ERR)
    {
        AfxMessageBox(_T("삭제할 메모를 목록에서 선택해 주세요."));
        return;
    }

    if (AfxMessageBox(_T("선택한 메모를 삭제하시겠습니까?"),
        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
    {
        return;
    }

    // 선택한 메모의 편집 창이 열려 있다면 찾아 둔다.
    // 목록에서 삭제한 뒤에는 다른 메모의 줄 번호가 바뀔 수 있다.
    CMemoDlg* openMemo = nullptr;

    for (const auto& memo : m_memoWindows)
    {
        if (memo->GetSafeHwnd() &&
            memo->GetMemoIndex() == static_cast<int>(selected))
        {
            openMemo = memo.get();
            break;
        }
    }

    // 편집 창의 ··· 메뉴에서 쓰던 삭제 함수를 재사용한다.
    if (OnMemoDeleted(static_cast<WPARAM>(selected), 0) == 0)
    {
        AfxMessageBox(_T("메모를 삭제하지 못했습니다."));
        return;
    }

    // 편집 중이던 창도 닫는다.
    // OnCancel()을 부르면 삭제한 내용을 다시 목록에 반영할 수 있다.
    if (openMemo != nullptr)
        openMemo->DestroyWindow();
}

void CPostitSystemProjectDlg::OnClose()
{
    OnCancel();
}

void CPostitSystemProjectDlg::OnCancel()
{
    // 아직 열린 편집 창도 읽되, 사용자가 선택할 때까지 원본은 건드리지 않는다.
    std::vector<MemoData> pending = m_memos;
    const bool hasOpenChanges = CollectPendingMemos(pending);

    if (hasOpenChanges || m_hasUnsavedFileChanges)
    {
        const int selected = AskToSaveBeforeExit(GetSafeHwnd());
        if (selected != IDYES && selected != IDNO)
            return;

        if (selected == IDYES && !SaveMemos(pending))
        {
            AfxMessageBox(_T("메모를 저장하지 못했습니다. 열린 메모를 확인하고 다시 시도해 주세요."));
            return;
        }
    }

    // 프로그램 종료 시 각 메모의 자동 저장 동작을 다시 실행하지 않는다.
    for (const auto& memo : m_memoWindows)
    {
        if (memo->GetSafeHwnd())
            memo->DestroyWindow();
    }
    CDialogEx::OnCancel();
}

bool CPostitSystemProjectDlg::CollectPendingMemos(std::vector<MemoData>& pending) const
{
    bool changed = false;

    for (const auto& window : m_memoWindows)
    {
        if (!window->GetSafeHwnd())
            continue;

        MemoData draft = window->ReadMemo();
        const int index = window->GetMemoIndex();

        if (index < 0)
        {
            CString trimmed = draft.text;
            trimmed.Trim();
            if (!trimmed.IsEmpty())
            {
                UpdateMemoTimestamp(draft, nullptr);
                pending.push_back(std::move(draft));
                changed = true;
            }
        }
        else if (static_cast<size_t>(index) < m_memos.size())
        {
            const MemoData& saved = m_memos[index];
            if (draft.text != saved.text || draft.color != saved.color ||
                draft.position != saved.position)
            {
                UpdateMemoTimestamp(draft, &saved);
                pending[index] = std::move(draft);
                changed = true;
            }
        }
    }

    return changed;
}

bool CPostitSystemProjectDlg::SaveMemos()
{
    m_hasUnsavedFileChanges = !SaveMemos(m_memos);
    return !m_hasUnsavedFileChanges;
}

bool CPostitSystemProjectDlg::SaveMemos(const std::vector<MemoData>& memos)
{
    const CString path = MemoFilePath();
    if (!m_canSaveMemos || path.IsEmpty() ||
        memos.size() > maximumMemoCount)
        return false;

    // 임시 파일에 먼저 쓴 뒤, 성공하면 기존 저장 파일을 교체한다.
    const CString temporary = path + _T(".tmp");

    try
    {
        CFile file(temporary, CFile::modeCreate | CFile::modeWrite);
        CArchive archive(&file, CArchive::store);

        archive << memoFileVersion << static_cast<int>(memos.size());

        for (const MemoData& memo : memos)
        {
            archive << memo.text << static_cast<DWORD>(memo.color)
                << memo.position.x << memo.position.y << memo.savedAt;
        }

        archive.Close();
        file.Close();
    }
    catch (CException* error)
    {
        error->Delete();
        return false;
    }

    return ::MoveFileEx(temporary, path,
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}

void CPostitSystemProjectDlg::LoadMemos()
{
    const CString path = MemoFilePath();
    if (path.IsEmpty())
        return;

    CFile file;
    CFileException openError;

    if (!file.Open(path, CFile::modeRead | CFile::shareDenyWrite, &openError))
    {
        // 첫 실행에는 저장 파일이 없어도 정상이다.
        if (openError.m_cause != CFileException::fileNotFound)
        {
            m_canSaveMemos = false;
            AfxMessageBox(_T("메모 파일을 열 수 없습니다."));
        }
        return;
    }

    std::vector<MemoData> loaded;

    try
    {
        CArchive archive(&file, CArchive::load);
        DWORD version = 0;
        int count = 0;
        archive >> version >> count;

        if ((version != 1 && version != memoFileVersion) ||
            count < 0 || count > maximumMemoCount)
            AfxThrowArchiveException(CArchiveException::badSchema);

        // 저장한 순서와 똑같이 읽는다.
        for (int i = 0; i < count; ++i)
        {
            MemoData memo;
            DWORD color = 0;

            archive >> memo.text >> color >> memo.position.x >> memo.position.y;
            if (version >= 2)
                archive >> memo.savedAt;

            memo.color = static_cast<COLORREF>(color);
            loaded.push_back(memo);
        }

        archive.Close();
    }
    catch (CException* error)
    {
        error->Delete();

        // 읽지 못한 기존 파일을 새 데이터로 덮어쓰지 않는다.
        m_canSaveMemos = false;
        AfxMessageBox(_T("파일이 손상되어 메모를 불러오지 못했습니다."));
        return;
    }

    CWnd* list = GetDlgItem(IDC_LIST_MEMOS);
    CWnd* emptyMessage = GetDlgItem(IDC_EMPTY_MESSAGE);
    if (list == nullptr || emptyMessage == nullptr)
    {
        m_canSaveMemos = false;
        return;
    }

    // 편집 창은 열지 않고 목록에 미리보기만 넣는다.
    for (const MemoData& memo : loaded)
    {
        const CString preview = MemoPreview(memo.text);
        const LRESULT row = list->SendMessage(LB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(preview.GetString()));

        if (row == LB_ERR || row == LB_ERRSPACE)
        {
            list->SendMessage(LB_RESETCONTENT);
            m_canSaveMemos = false;
            AfxMessageBox(_T("메모를 목록에 표시하지 못했습니다."));
            return;
        }
    }

    m_memos.swap(loaded);
    list->Invalidate(FALSE);
    list->ShowWindow(m_memos.empty() ? SW_HIDE : SW_SHOW);
    emptyMessage->ShowWindow(m_memos.empty() ? SW_SHOW : SW_HIDE);
}

void CPostitSystemProjectDlg::OnGetMinMaxInfo(MINMAXINFO* info)
{
    CDialogEx::OnGetMinMaxInfo(info);

    // 입력 영역과 ··· 버튼이 들어갈 최소 내부 크기
    CRect minimum(0, 0, 216, 138);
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

void CPostitSystemProjectDlg::OnDrawItem(
    int controlId, LPDRAWITEMSTRUCT draw)
{
    if (controlId != IDC_LIST_MEMOS || draw->CtlType != ODT_LISTBOX)
    {
        CDialogEx::OnDrawItem(controlId, draw);
        return;
    }

    // 먼저 줄 전체를 목록 배경색으로 칠한다.
    CDC* dc = CDC::FromHandle(draw->hDC);
    CRect row(draw->rcItem);
    dc->FillSolidRect(row, ::GetSysColor(COLOR_WINDOW));

    if (draw->itemID == static_cast<UINT>(-1) ||
        draw->itemID >= m_memos.size())
        return;

    // 카드 영역을 조금 줄여서 카드 사이에 여백을 만든다.
    const UINT dpi = ::GetDpiForWindow(draw->hwndItem);
    CRect card = row;
    card.DeflateRect(MulDiv(6, dpi, 96), MulDiv(3, dpi, 96));
    if (card.IsRectEmpty())
        return;

    const MemoData& memo = m_memos[draw->itemID];

    // 기본 흰색 메모는 목록에서 연한 파랑으로 표시한다.
    const COLORREF background = memo.color == RGB(255, 255, 255)
        ? RGB(231, 239, 249) : memo.color;
    dc->FillSolidRect(card, background);

    // 선택한 카드만 테두리를 진하게 그린다.
    const bool selected = (draw->itemState & ODS_SELECTED) != 0;
    const COLORREF border = selected ? RGB(50, 93, 143) : RGB(205, 214, 226);
    dc->Draw3dRect(card, border, border);

    CRect textRect = card;
    textRect.DeflateRect(MulDiv(12, dpi, 96), 0);
    if (textRect.IsRectEmpty())
        return;

    const int savedDC = dc->SaveDC();
    if (savedDC == 0)
        return;

    const HFONT font = reinterpret_cast<HFONT>(
        ::SendMessage(draw->hwndItem, WM_GETFONT, 0, 0));
    if (font != nullptr)
        ::SelectObject(draw->hDC, font);

    dc->SetBkMode(TRANSPARENT);
    const CString timeLabel = MemoTimeLabel(memo.savedAt);
    if (!timeLabel.IsEmpty())
    {
        const int width = dc->GetTextExtent(timeLabel).cx;
        const int gap = MulDiv(12, dpi, 96);

        // 날짜 영역을 오른쪽에 확보하고, 왼쪽 글자가 겹치지 않게 한다.
        if (textRect.Width() > width + 3 * gap)
        {
            CRect timeRect = textRect;
            timeRect.left = timeRect.right - width;
            dc->SetTextColor(RGB(69, 83, 102));
            dc->DrawText(timeLabel, timeRect,
                DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
            textRect.right = timeRect.left - gap;
        }
    }

    dc->SetTextColor(RGB(30, 40, 54));

    // 긴 첫 줄은 카드 안에서 말줄임표로 표시한다.
    dc->DrawText(MemoPreview(memo.text), textRect,
        DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    dc->RestoreDC(savedDC);
}