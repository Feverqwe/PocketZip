#pragma once

#include <QString>
#include <memory>

class QtPanelDirectoryWatch {
  public:
    static std::shared_ptr<QtPanelDirectoryWatch> Open(const QString &path);
    ~QtPanelDirectoryWatch();

    bool TracksDirectory() const;
    quint64 Revision() const;

  private:
    struct State;
    explicit QtPanelDirectoryWatch(std::unique_ptr<State> state);
    std::unique_ptr<State> state_;
};
