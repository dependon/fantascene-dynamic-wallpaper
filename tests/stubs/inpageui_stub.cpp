/*
 * 测试桩：InPageUi 静态方法空实现。
 *
 * IconView 在页内化改造后引用了 InPageUi 的弹窗/选择器静态方法。
 * 单元测试（offscreen）不测这些弹窗，仅提供链接所需的符号，
 * 避免把整个 inpageui.cpp 及其 UI 依赖链拖入测试二进制。
 */

#include "utils/inpageui.h"

void InPageUi::attach(QWidget *) {}
void InPageUi::detach(QWidget *) {}
bool InPageUi::isAttached() { return false; }
QWidget *InPageUi::layerWidget() { return nullptr; }

void InPageUi::notify(Kind, const QString &, const QString &) {}
void InPageUi::notify(QWidget *, Kind, const QString &, const QString &) {}
void InPageUi::info(const QString &, const QString &) {}
void InPageUi::info(QWidget *, const QString &, const QString &) {}
void InPageUi::success(const QString &, const QString &) {}
void InPageUi::success(QWidget *, const QString &, const QString &) {}
void InPageUi::warning(const QString &, const QString &) {}
void InPageUi::warning(QWidget *, const QString &, const QString &) {}
void InPageUi::error(const QString &, const QString &) {}
void InPageUi::error(QWidget *, const QString &, const QString &) {}

bool InPageUi::confirm(const QString &, const QString &) { return false; }
bool InPageUi::confirm(QWidget *, const QString &, const QString &) { return false; }

void InPageUi::alert(QWidget *, Kind, const QString &, const QString &) {}

QColor InPageUi::pickColor(const QColor &c, bool) { return c; }
QColor InPageUi::pickColor(QWidget *, const QColor &c, bool) { return c; }

QString InPageUi::pickFile(QWidget *, const FileRequest &) { return QString(); }
QStringList InPageUi::pickFiles(QWidget *, const FileRequest &) { return QStringList(); }

bool InPageUi::showPanel(QWidget *, bool, bool) { return false; }
void InPageUi::pushCard(QWidget *, bool, bool) {}
void InPageUi::popCard() {}
void InPageUi::hidePanel() {}
bool InPageUi::hasPanel() { return false; }
QWidget *InPageUi::currentPanel() { return nullptr; }
