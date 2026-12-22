// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once

#include <QVariantMap>

class QScreen;
namespace ads { class CDockManager; }

namespace CrossEngineEditor
{
    class ViewPaneRegistry;

    //! Persists the wrapper geometry and ADS state as one recoverable layout.
    class PaneLayout final
    {
    public:
        PaneLayout(ads::CDockManager& manager, ViewPaneRegistry& registry);
        void Save(const QString& group) const;
        bool Restore(const QString& group);
        bool RestoreFactory();
        void SizeDefaultDocks();
        static void EnsureReachable(ads::CDockManager& manager, QScreen* removed = nullptr);

    private:
        struct Snapshot
        {
            QByteArray geometry;
            QByteArray state;
            QVariantMap instances;
            int version = 1;
        };

        Snapshot Capture() const;
        bool Apply(const Snapshot& next, bool rollback = false);
        ads::CDockManager& m_manager;
        ViewPaneRegistry& m_registry;
        Snapshot m_factory;
        bool m_protectSession = false;
    };
}
