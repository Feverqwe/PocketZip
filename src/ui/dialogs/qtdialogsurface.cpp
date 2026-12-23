#include "ui/dialogs/qtdialogsurface.h"
#include "ui/theme/qtuitheme.h"
#include <QApplication>
#include <QEvent>
#include <QMessageBox>
#include <QStyleHints>
#include <QWidget>

namespace {
class DialogSurface final : public QObject {
    QWidget &window_;
    void Apply() {
        const auto colors = QtUiTheme::colors();
        auto palette = QApplication::palette();
        for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
            // Resolve native roles explicitly against the application, rather
            // than inheriting a file window's selection palette through parent.
            for (int index = 0; index < QPalette::NColorRoles; ++index) {
                const auto role = QPalette::ColorRole(index);
                if (role != QPalette::NoRole)
                    palette.setBrush(group, role, palette.brush(group, role));
            }
            palette.setColor(group, QPalette::Window, colors.window);
            palette.setColor(group, QPalette::Base, colors.surface);
            palette.setColor(group, QPalette::AlternateBase, colors.window);
            const auto text = group == QPalette::Disabled ? colors.subtle : colors.text;
            palette.setColor(group, QPalette::WindowText, text);
            palette.setColor(group, QPalette::Text, text);
            palette.setColor(group, QPalette::ButtonText, text);
            if (qobject_cast<QMessageBox *>(&window_)) {
                palette.setColor(group, QPalette::Button, colors.secondary);
                palette.setColor(group, QPalette::Mid, colors.stroke);
                palette.setColor(group, QPalette::Midlight, colors.hover);
                palette.setColor(group, QPalette::Highlight, colors.accent);
            }
        }
        if (window_.palette() != palette)
            window_.setPalette(palette);
        window_.setAutoFillBackground(true);
    }
    bool eventFilter(QObject *, QEvent *event) override {
        if (event->type() == QEvent::ApplicationPaletteChange ||
            event->type() == QEvent::StyleChange)
            Apply();
        return false;
    }

  public:
    explicit DialogSurface(QWidget &window) : QObject(&window), window_(window) {
        window.installEventFilter(this);
        connect(QApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
                [this] { Apply(); });
        Apply();
#ifdef Q_OS_MACOS
        if (qobject_cast<QMessageBox *>(&window_)) {
            // Cocoa can draw inactive message-box captions in black even
            // when the application uses a dark Qt palette.
            window_.setStyleSheet(QStringLiteral(
                "QPushButton { color: palette(button-text); background: palette(button);"
                " border: 1px solid palette(mid); border-radius: 6px; padding: 5px 12px; }"
                "QLabel#qt_msgbox_informativelabel { font-weight: normal; }"
                "QPushButton:hover { background: palette(midlight); }"
                "QPushButton:default, QPushButton:focus { border-color: palette(highlight); }"));
        }
#endif
    }
};
} // namespace

void QtApplyDialogSurface(QWidget &window) { new DialogSurface(window); }
