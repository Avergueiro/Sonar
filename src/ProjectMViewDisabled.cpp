#include "ProjectMView.h"
ProjectMView::ProjectMView(QQuickItem *parent):ProjectMViewBase(parent) {
 // Preserve the QML API and activate its existing spectrum fallback.
 m_error=QStringLiteral("projectM desativado nesta compila\u00e7\u00e3o; usando o espectro.");
}
