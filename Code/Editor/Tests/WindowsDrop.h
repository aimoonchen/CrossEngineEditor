// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once

#include <shlobj.h>
#include <wrl/client.h>

namespace CrossEngineEditor
{
    // Deliver the Outliner model's bytes to qwindows via its registered OLE
    // target. This covers the receiving side, not the OS DoDragDrop loop.
    inline bool DropOnOutliner(QTreeView& tree, const QModelIndex& from, const QModelIndex& to)
    {
        using Microsoft::WRL::ComPtr;
        tree.scrollTo(to);
        const auto point = tree.visualRect(to).center();
        auto* viewport = tree.viewport();
        auto* host = viewport->window();
        const auto hwnd = reinterpret_cast<HWND>(host->winId());
        DWORD pid{};
        if (!from.isValid() || !to.isValid() || tree.indexAt(point) != to ||
            GetWindowThreadProcessId(hwnd, &pid) != GetCurrentThreadId() || pid != GetCurrentProcessId())
        {
            return false;
        }
        // Only the test's own Qt HWND. Windows exposes this registration
        // property on the tested builds. Fail explicitly when unavailable.
        ComPtr<IDropTarget> target = static_cast<IDropTarget*>(GetPropW(hwnd, L"OleDropTargetInterface"));
        ComPtr<IDataObject> data;
        std::unique_ptr<QMimeData> mime(tree.model()->mimeData({ from }));
        if (!target || !mime || mime->formats().size() != 1 ||
            FAILED(SHCreateDataObject(nullptr, 0, nullptr, nullptr, IID_PPV_ARGS(&data))))
        {
            qWarning("Cannot get Outliner OLE interfaces: target=%d, data=%d", bool(target), bool(data));
            return false;
        }
        const auto type = mime->formats().front();
        const auto bytes = mime->data(type);
        FORMATETC format{ static_cast<CLIPFORMAT>(RegisterClipboardFormatW(qUtf16Printable(type))),
            nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        STGMEDIUM storage{};
        storage.tymed = TYMED_HGLOBAL;
        storage.hGlobal = GlobalAlloc(GMEM_MOVEABLE, bytes.size());
        void* buffer = storage.hGlobal ? GlobalLock(storage.hGlobal) : nullptr;
        if (!buffer)
        {
            GlobalFree(storage.hGlobal);
            return false;
        }
        memcpy(buffer, bytes.constData(), bytes.size());
        GlobalUnlock(storage.hGlobal);
        if (FAILED(data->SetData(&format, &storage, TRUE)))
        {
            ReleaseStgMedium(&storage);
            return false;
        }
        const auto client = viewport->mapTo(host, point) * host->devicePixelRatioF();
        POINT native{ client.x(), client.y() };
        if (!ClientToScreen(hwnd, &native))
        {
            return false;
        }
        const POINTL destination{ native.x, native.y };
        const DWORD allowed = tree.defaultDropAction() == Qt::MoveAction ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
        DWORD enter = allowed, over = allowed, drop = allowed;
        if (FAILED(target->DragEnter(data.Get(), MK_LBUTTON, destination, &enter)))
        {
            return false;
        }
        if (FAILED(target->DragOver(MK_LBUTTON, destination, &over)) || !over)
        {
            qWarning("Outliner OLE refused: enter=%lu over=%lu", enter, over);
            target->DragLeave();
            return false;
        }
        const auto result = target->Drop(data.Get(), 0, destination, &drop);
        qInfo("Outliner OLE screen=(%ld,%ld) enter=%lu over=%lu drop=%lu hr=%lx",
            native.x, native.y, enter, over, drop, result);
        QApplication::processEvents();
        return SUCCEEDED(result) && drop == allowed;
    }
}
