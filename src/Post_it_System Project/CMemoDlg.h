#pragma once

#include "afxdialogex.h"
#include "resource.h"

// 편집 창에서 목록 창으로 메모 내용을 전달할 때 쓸 메시지
constexpr UINT WM_MEMO_COMMITTED = WM_APP + 1;

// 편집 창이 목록 창에 메모 삭제를 요청할 때 사용한다.
constexpr UINT WM_MEMO_DELETED = WM_APP + 2;

struct MemoData
{
    CString text;      // 메모 전체 내용
    COLORREF color;    // 입력 칸의 배경색
    CPoint position;   // 창의 왼쪽 위 화면 좌표
    LONGLONG savedAt = 0;  // 0이면 저장 시간 정보가 없는 메모
};

// 포스트잇 편집 창 하나를 담당하는 클래스
class CMemoDlg : public CDialogEx
{
public:
    // pParent에는 이 메모를 열어 준 목록 창을 전달한다.
    explicit CMemoDlg(CWnd* pParent = nullptr);
    // 현재 편집 중인 메모가 목록의 몇 번째 줄인지 기록한다.
    void SetMemoIndex(int index) { m_memoIndex = index; }
    void ApplyMemoColor(COLORREF color);
    MemoData ReadMemo() const;
    int GetMemoIndex() const { return m_memoIndex; }
    afx_msg void OnBnClickedButtonMemoMenu();
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_MEMO_DIALOG };
#endif

protected:
    // Enter가 대화 상자의 기본 확인 동작으로 이어질 때 호출된다.
    void OnOK() override;

    // Esc 등으로 메모 창을 닫을 때 호출된다.
    void OnCancel() override;

    // 제목 표시줄의 X를 누르면 호출된다.
    afx_msg void OnClose();

    // Windows 메시지와 처리 함수를 연결하기 위한 선언이다.
    DECLARE_MESSAGE_MAP()

    BOOL OnInitDialog() override;
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);

    afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);

private:
    int m_memoIndex = -1;  // 목록에 아직 없는 새 메모
    CBrush m_memoBrush;                        // 입력 칸 배경을 칠하는 데 사용
    COLORREF m_memoColor = RGB(255, 255, 255);
};