#pragma once

#include <QtGlobal>

class QApplication;

qint64 nativeFrameAgeUs(qint64 sourceTimeUs);
int verifyDesktop(QApplication& app, bool native, bool perShot, bool display);
