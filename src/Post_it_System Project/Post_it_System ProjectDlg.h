#pragma once

#include "afxdialogex.h"
#include "resource.h"
#include "CMemoDlg.h"  // 목록 창에서 CMemoDlg를 사용한다.
#include <list>
#include <memory>
#include <vector>

// 프로그램을 실행하면 먼저 나오는 메모 목록 창
class CPostitSystemProjectDlg : public CDialogEx
{
public:
    explicit CPostitSystemProjectDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
    // 리소스 편집기에서 이 클래스에 연결되는 대화 상자 ID
    enum { IDD = IDD_POST_IT_SYSTEM_PROJECT_DIALOG };
#endif

protected:
    // MFC에서 대화 상자와 컨트롤의 데이터를 연결하는 함수들
    BOOL OnInitDialog() override;
    afx_msg void OnDrawItem(int controlId, LPDRAWITEMSTRUCT draw);
    afx_msg void OnMeasureItem(int controlId, LPMEASUREITEMSTRUCT measure);
    void OnCancel() override;
    afx_msg void OnClose();

    // Visual Studio가 만든 기본 창 처리 함수들
    afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
    afx_msg void OnPaint();
    afx_msg HCURSOR OnQueryDragIcon();

    // 목록 창의 + 새 메모 버튼을 눌렀을 때 실행된다.
    afx_msg void OnBnClickedButtonNewMemo();
    afx_msg void OnMemoListDoubleClick();
    afx_msg void OnSearchChanged();
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    void OpenMemo(int memoIndex);

    DECLARE_MESSAGE_MAP()

private:
    HICON m_hIcon;

    // 버튼 함수가 끝난 뒤에도 메모 창 객체가 살아 있도록
    // 목록 창이 메모 창 객체들을 보관한다.
    std::list<std::unique_ptr<CMemoDlg>> m_memoWindows;

    // 이 두 줄을 추가
    afx_msg LRESULT OnMemoCommitted(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnMemoDeleted(WPARAM wParam, LPARAM lParam);
    std::vector<MemoData> m_memos;
    CString m_searchText;
    // 화면의 목록 행을 m_memos의 원본 인덱스와 연결한다.
    std::vector<int> m_visibleMemoIndices;
    void RefreshMemoList(int selectedMemoIndex = -1);
    int GetSelectedMemoIndex() const;
    bool SaveMemos();
    bool SaveMemos(const std::vector<MemoData>& memos);
    bool CollectPendingMemos(std::vector<MemoData>& pending) const;
    void LoadMemos();
    bool m_canSaveMemos = true;
    bool m_hasUnsavedFileChanges = false;
public:
    afx_msg void OnBnClickedButtonDeleteSelected();
};