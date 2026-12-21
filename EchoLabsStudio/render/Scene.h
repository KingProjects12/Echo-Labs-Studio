#pragma once
#include "lyrics/Lyrics.h"
#include <QImage>
#include <QPointF>
namespace cls {
struct DrawPiece {
    Piece code;
    int offset=0;
};
struct Row {
    int number=0,start=0,end=0,letters=0;
    QVector<DrawPiece> pieces;
};
QVector<Row> layout(const Project &project);
struct Cursor { float x=0,y=0,intensity=0,fade=1,r=.78f,g=.012f,b=.11f; };
class DirectX {
public:
    virtual ~DirectX()=default;
    virtual bool composite(const QImage &ink,const Cursor &params,QImage &out)=0;
    static std::unique_ptr<DirectX> create(const QImage &background);
};
class Scene {
    QImage base,layer;
    std::unique_ptr<DirectX> dx;
    bool initialized=false;
    int width=0;
    QString paletteId;
    void prepare(int targetWidth,const QString &palette);
public:
    QImage frame(const Project &p,const QVector<Row> &rows,double localMs,int targetWidth=1080);
    bool accelerated()const {return bool(dx);}
};
void loadFonts();
}
