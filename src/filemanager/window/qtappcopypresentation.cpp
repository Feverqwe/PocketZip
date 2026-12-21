// Qt execution and publication continuation for native CApp::CopyToPeer.
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtapppresentation.h"
#include "filemanager/window/qtwindowworkspace.h"
#include <QScopedValueRollback>

void QtAppPresentation::ExecuteCopy(unsigned sourceIndex,
                                    const QString &destination,
                                    const CRecordVector<UInt32> &indices, QtCopyRoute route) {
    if (window_.app_.QtOperations().closed() || sourceIndex >= kNumPanelsMax)
        return;
    window_.activatePanelUi(sourceIndex);
    if (!window_.app_.QtOperations().Begin(QtAppOperationState::Kind::Operation)) {
        window_.app_.CompleteCopy(true, false);
        return;
    }
    copy_.emplace(sourceIndex, window_.workspace_->InteractionRevision());
    {
        QScopedValueRollback<bool> executing(copy_->executing, true);
        window_.executeCopyDestination(sourceIndex, destination, indices, route);
    }
    if (window_.projectedUi().state != MainWindow::State::Operating &&
        window_.app_.QtOperations().kind() == QtAppOperationState::Kind::Operation) {
        window_.app_.QtOperations().End();
        window_.refreshActions();
    }
    if (window_.projectedUi().state != MainWindow::State::Operating)
        CopyFinished();
}

void QtAppPresentation::CopyFinished(bool preserveSourceSelection) {
    if (!copy_)
        return;
    copy_->finished = true;
    copy_->preserveSourceSelection |= preserveSourceSelection;
    CompleteCopyIfReady();
}

void QtAppPresentation::CompleteCopyIfReady() {
    if (!copy_ || copy_->executing || !copy_->finished || window_.app_.QtOperations().active())
        return;
    if (copy_->refreshDestination && !window_.app_.QtOperations().closed()) {
        copy_->refreshDestination = false;
        QScopedValueRollback<bool> publishing(copy_->executing, true);
        const unsigned destination =
            1 - copy_->source;
        RefreshCopyPanel(destination);
    }
    if (window_.app_.QtOperations().active())
        return;
    const unsigned source = copy_->source;
    const bool preserveSourceSelection = copy_->preserveSourceSelection;
    const bool restoreSourceFocus = copy_->interaction == window_.workspace_->InteractionRevision();
    // Panel activation and source completion can re-enter action refresh.
    // Release this request first so it cannot be completed a second time.
    copy_.reset();
    if (restoreSourceFocus && !window_.app_.QtOperations().closed())
        window_.activatePanelUi(source);
    window_.app_.CompleteCopy(preserveSourceSelection, restoreSourceFocus);
    window_.refreshActions();
}

void QtAppPresentation::CopyDestinationRefreshed(unsigned index) {
    if (!copy_)
        return;
    const unsigned destination = 1 - copy_->source;
    if (index == destination)
        copy_->refreshDestination = false;
}

void QtAppPresentation::RefreshCopyPanel(unsigned index) {
    CopyDestinationRefreshed(index);
    if (!window_.app_.RefreshCopyPanel(index))
        window_.app_.Panels[index].OnReload();
}
