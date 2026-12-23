// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once

#include <QSaveFile>

namespace CrossEngineEditor::SystemInput
{
    // Only the opt-in desktop runner can supply input. No global injection
    // inside the editor, and no fallback to a message if the runner stops.
    inline bool Enabled()
    {
        return !qEnvironmentVariableIsEmpty("CEE_SYSTEM_INPUT_DIR");
    }

    inline void Request(HWND window, const char* operation, int a, int b, int c = 0, int d = 0)
    {
        const auto pid = GetCurrentProcessId();
        DWORD owner{};
        if (GetWindowThreadProcessId(window, &owner) != GetCurrentThreadId() || owner != pid)
        {
            qFatal("System input target is not a test window");
        }
        static int next = 0;
        const auto path = qEnvironmentVariable("CEE_SYSTEM_INPUT_DIR") + "/" +
            QString::number(pid) + "-" + QString::number(++next);
        const auto line = QByteArray::number(quintptr(window)) + ' ' + operation + ' ' +
            QByteArray::number(a) + ' ' + QByteArray::number(b) + ' ' + QByteArray::number(c) + ' ' + QByteArray::number(d);
        QSaveFile request(path + ".request");
        if (!request.open(QIODevice::WriteOnly) || request.write(line) != line.size() || !request.commit())
        {
            qFatal("Cannot send system input request");
        }
        QElapsedTimer timeout;
        timeout.start();
        const auto done = path + ".done";
        while (!QFile::exists(done))
        {
            // A press can run a nested menu, modal dialog or the OLE loop.
            QApplication::processEvents();
            if (timeout.elapsed() > 8000 && !QFile::exists(done))
            {
                qFatal("System input request timed out");
            }
            Sleep(2);
        }
        QApplication::processEvents();
        qInfo("System input delivered %s", line.constData());
    }

    inline POINT ScreenPoint(HWND hwnd, const QPoint& client)
    {
        POINT position{ client.x(), client.y() };
        if (!ClientToScreen(hwnd, &position))
        {
            qFatal("Cannot locate test window");
        }
        return position;
    }

    enum class DropOutcome { Delivered, Rejected };

    inline bool Drag(QTreeView& tree, const QModelIndex& from, const QModelIndex& to,
        DropOutcome expected = DropOutcome::Delivered)
    {
        auto* viewport = tree.viewport();
        auto* host = viewport->window();
        auto hwnd = reinterpret_cast<HWND>(host->winId());
        const auto start = tree.visualRect(from).center();
        const auto end = tree.visualRect(to).center();
        if (!from.isValid() || !to.isValid() || tree.indexAt(start) != from || tree.indexAt(end) != to)
        {
            return false;
        }
        const auto a = ScreenPoint(hwnd, viewport->mapTo(host, start) * host->devicePixelRatioF());
        const auto b = ScreenPoint(hwnd, viewport->mapTo(host, end) * host->devicePixelRatioF());
        struct Observer final : QObject
        {
            bool eventFilter(QObject*, QEvent* event) override
            {
                if (event->type() == QEvent::DragEnter) { ++enters; }
                if (event->type() == QEvent::DragMove) { ++moves; }
                if (event->type() == QEvent::Drop) { ++drops; }
                return false;
            }
            int enters{}, moves{}, drops{};
        } observer;
        viewport->installEventFilter(&observer);
        Request(hwnd, "drag", a.x, a.y, b.x, b.y);
        qInfo("System Outliner drag enters=%d moves=%d drops=%d", observer.enters, observer.moves, observer.drops);
        return observer.enters && observer.moves &&
            observer.drops == (expected == DropOutcome::Delivered ? 1 : 0);
    }
}
