#pragma once
#include "render/Scene.h"
class QPainter;

namespace cls {
// New layouts use the same logical coordinates and clipped audio clock as Scene.
void drawTemplate(QPainter &,const Project &,const QVector<Row> &,double localMs,double bass);
}
