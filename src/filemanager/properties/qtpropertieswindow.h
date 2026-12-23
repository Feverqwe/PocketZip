#pragma once
#include "filemanager/properties/qtpropertieschecksums.h"
#include "filemanager/properties/qtpropertyreport.h"
#include "ui/controls/qtmetadatarows.h"
#include <QDialog>
#include <functional>

class QLabel;
class QtItemNames;
class QPushButton;
class QtSourceSummary;
class QtDisclosure;
class QVBoxLayout;

class QtPropertiesWindow final : public QDialog {
    Q_OBJECT
  public:
    using CalculateSize = std::function<HRESULT(QWidget *, UInt64 &)>;

    explicit QtPropertiesWindow(QtPropertyReport report, QWidget *parent = nullptr,
                                std::function<QWidget *()> returnFocus = {},
                                const QStringList &checksumMethods = {},
                                QtPropertiesChecksums::Calculate calculate = {},
                                CalculateSize calculateSize = {});
    QString Information() const;
    void done(int result) override;

  protected:
    void changeEvent(QEvent *event) override;

  private:
    struct ValueRow {
        unsigned source;
        QtPropertyReport::Scope scope;
        QtMetadataRows::Row controls;
    };
    struct Section {
        qsizetype group;
        QtDisclosure *control;
    };
    QtPropertyReport report_;
    std::function<QWidget *()> returnFocus_;
    QtSourceSummary *summary_ = nullptr;
    QLabel *location_ = nullptr, *size_ = nullptr, *modified_ = nullptr;
    QPushButton *calculateSize_ = nullptr;
    std::optional<UInt64> calculatedSize_;
    QtItemNames *selectedNames_ = nullptr;
    QtPropertiesChecksums *checksums_ = nullptr;
    QList<ValueRow> rows_;
    QList<Section> sections_;
    bool IsPrimaryComment(QtPropertyReport::Scope scope, unsigned row) const;
    void AddPropertyRow(QtMetadataRows &values, QtPropertyReport::Scope scope,
                        unsigned row, QtMetadataRows::ValueLayout layout);
    void BuildGroup(qsizetype index, QVBoxLayout &layout);
    void Refresh();
    QString SummaryName() const;
    QString SummaryType() const;
    QString SummarySize() const;
    QString ReportedSize() const;
    QString SummaryModified() const;
    QString SummaryLocation() const;
    QString Caption(unsigned row, QtPropertyReport::Scope scope, bool compact = false) const;
    QString Value(unsigned row) const;
    QString PropertyValue(const QtPropertyReport::Group &group, UInt32 id,
                          bool detail = false) const;
    QString GroupTitle(const QtPropertyReport::Group &group) const;
};
