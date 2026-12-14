// ListModel.h -- a sortable list of items shown in a menu list box (net lobby, session,
// Ubi.com lobby, results...).  Each row keeps the item's index, the item and its text.
// The list box is bound to the model by CListModelCtl (0x4af200).
//
// Written by worker H (net lobby/session/sync pages).  Every page instantiates the
// template with its own item type, so each TU gets its own copies of the vector/sort
// helpers (sh3.exe: NetLobby 0x481690.., NetSession 0x4844a0..); identical copies were
// folded by /OPT:ICF into later TUs (0x48c800.., 0x48e7b0, 0x48fb60, 0x48ffc0).
// Only .cpp files include this (it pulls in <vector>/<string>).  Part of sh3.exe.
//
// How a page uses it: a subclass supplies the source (GetCount / GetItem, e.g. the sessions or
// players the multiplayer session reports), a stable key per source index (GetKey, so the
// selection survives a rebuild or re-sort), the column comparison (Compare) and the row text
// (FormatRow, tab-formatted menu text).  Rebuild re-reads the source; GetVersion changes whenever
// the source or the order changed, which tells the bound list box to redraw.
#pragma once

#include <vector>
#include <string>
#include <algorithm>
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

template <class T>
class TListModel {
public:
    struct Row {
        int m_index;            // +0x00  index in the source
        T m_item;               // +0x04
        std::string m_text; SH3_STL_PAD     // +0x08
        // FITTED (no code: ??_GRow inlines it): ??_GRow waits for this later-IL member, which puts
        // vector<Row>'s _Destroy/_Tidy one end sweep later, as in sh3.exe's PageNetClassament
        // (Pages TU_MAP "Network pages, 2026-11-10 netpg2 pass").
        static void operator delete(void* p) { ::operator delete(p); }
    };

    TListModel()
    {
        m_sortCol = -1;
        m_sel = -1;
        m_selKey = -1;
        m_version = 0;
#ifndef LISTMODEL_NO_CTOR_SORT
        Sort(-1);   // FITTED (no code: m_sortCol == -1): defers the ctor past Sort (Pages TU_MAP "Network pages")
#endif
    }

    virtual int GetRowCount() { return m_rows.size(); }                 // [0]
    virtual const char* GetRowText(int i)                               // [1]
    {
        if (i >= 0 && (unsigned int)i < m_rows.size()) {
            FormatRow(m_rows[i].m_item, m_rows[i].m_text);
            return m_rows[i].m_text.c_str();
        }
        return 0;
    }
    virtual int GetKey(int index) = 0;                                  // [2]
    virtual void Rebuild()                                              // [3]
    {
        m_rows.clear();
        for (int i = 0; i < GetCount(); i++) {
            Row r;
            r.m_item = GetItem(i);
            r.m_index = i;
            m_rows.push_back(r);
        }
        int col = m_sortCol;
        m_sortCol = -1;
        Sort(col);
        UpdateSelection();
    }
    virtual int GetSelection()                                          // [4]
    {
        if (m_sel != -1) {
            if (m_sel >= (int)m_rows.size() || GetKey(m_rows[m_sel].m_index) != m_selKey)
                UpdateSelection();
        }
        return m_sel;
    }
    virtual void SetSelection(int i)                                    // [5]
    {
        m_sel = i < (int)m_rows.size() ? i : -1;
        m_selKey = m_sel != -1 ? GetKey(m_rows[m_sel].m_index) : -1;   // 0x48ffc0 (ICF copy)
    }
    virtual int GetVersion() { return GetSourceVersion() + m_version; } // [6]
    virtual int GetCount() = 0;                                         // [7]
    virtual T GetItem(int i) = 0;                                       // [8]
    virtual bool Compare(T a, T b, int col) = 0;                        // [9]
    virtual void FormatRow(T item, std::string& text) = 0;              // [10]
    virtual int GetSourceVersion() = 0;                                 // [11]

    void UpdateSelection()
    {
        m_sel = -1;
        for (unsigned int i = 0; i < m_rows.size(); i++) {
            if (GetKey(m_rows[i].m_index) == m_selKey) {
                m_sel = i;
                break;
            }
        }
        if (m_sel == -1)
            m_selKey = -1;
    }
    T GetSelectedItem()
    {
        if (m_sel != -1)
            return m_rows[m_sel].m_item;
        return 0;
    }
    // std::sort takes a plain function, so the model being sorted is passed through s_sorting.
    static bool SortPred(const Row& a, const Row& b)
    {
        return s_sorting->Compare(a.m_item, b.m_item, s_sorting->m_sortCol);
    }
    // Sorts by column `col` (-1: keep the source order); a no-op if already sorted by it.
    void Sort(int col)
    {
        if (m_sortCol != col) {
            m_sortCol = col;
            if (col != -1) {
                s_sorting = this;
                std::sort(m_rows.begin(), m_rows.end(), SortPred);
                s_sorting = 0;
                m_version++;
            }
        }
    }

    std::vector<Row> m_rows; SH3_STL_PAD    // +0x04
    int m_sortCol;              // +0x14  -1: unsorted
    int m_sel;                  // +0x18  selected row or -1
    int m_selKey;               // +0x1c  GetKey() of the selected row
    int m_version;              // +0x20  bumped by every sort

    static TListModel* s_sorting;   // the model std::sort is running on (one per TU)
};

template <class T> TListModel<T>* TListModel<T>::s_sorting;

// Binds a list box to a model (Menu library, 0x4af200).
#include "../../Menu/ListModelCtl.h"
