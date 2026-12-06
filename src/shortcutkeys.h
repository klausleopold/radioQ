#pragma once

#include <QKeySequence>
#include <QObject>

// Keep recorded and existing shortcut strings in Qt's portable format.
class ShortcutKeys : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    Q_INVOKABLE QString record(int key, int modifiers) const {
        switch (key) {
        case 0:
        case Qt::Key_unknown:
        case Qt::Key_Shift:
        case Qt::Key_Control:
        case Qt::Key_Alt:
        case Qt::Key_Meta:
        case Qt::Key_AltGr:
            return {};
        default:
            return QKeySequence(QKeyCombination(Qt::KeyboardModifiers::fromInt(modifiers),
                                                static_cast<Qt::Key>(key))).toString(QKeySequence::PortableText);
        }
    }

    Q_INVOKABLE bool conflicts(const QString &first, const QString &second) const {
        const auto a = QKeySequence::fromString(first, QKeySequence::PortableText);
        const auto b = QKeySequence::fromString(second, QKeySequence::PortableText);
        return !a.isEmpty() && !b.isEmpty() &&
               (a.matches(b) != QKeySequence::NoMatch || b.matches(a) != QKeySequence::NoMatch);
    }
};
