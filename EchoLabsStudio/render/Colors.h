#pragma once
#include <QColor>
#include <QString>

namespace cls {
// The original red scene has some intentionally different shades for each
// element. Keep those exact RGB values when loading projects made before 0.9.2.
struct Colors {
    QRgb top,body,foot,atmosphere,accent,light,text,secondary,muted,rule,band,shine;
    bool classic=false;
    QColor pick(QRgb role,QRgb original,int alpha=255) const {
        QColor c=QColor::fromRgb(classic?original:role);c.setAlpha(alpha);return c;
    }
    static QColor withAlpha(QRgb role,int alpha){
        auto c=QColor::fromRgb(role);c.setAlpha(qBound(0,alpha,255));return c;
    }
};
inline const Colors &colorsFor(const QString &id){
    static const Colors coal{
        0x0d0e0f,0x101113,0x050607,0x4c4130,0xf2c683,0xffe3b4,
        0xfaf8f2,0xdcd9d1,0xaca89f,0x454341,0x624628,0xb77421};
    static const Colors graphite{
        0x1e2935,0x18232f,0x0a1016,0x285675,0x76d8f9,0xc3f2ff,
        0xf3f9ff,0xc7d6e2,0x99b8cd,0x3b546a,0x1c5570,0x237cab};
    static const Colors wine{
        0x270e1b,0x30111f,0x10070e,0x70213f,0xff94af,0xffcdd9,
        0xfff6f6,0xf1ccd6,0xd79bb2,0x663347,0x782143,0xb9385f};
    static const Colors violet{
        0x170f29,0x211638,0x0c0814,0x623599,0xc3a0ff,0xe5d7ff,
        0xf9f6ff,0xded3f7,0xb39fd0,0x52416d,0x56328a,0x7b4cda};
    static const Colors red{
        0x0d050d,0x12050d,0x040408,0x4f0018,0xff3155,0xffc1d0,
        0xfff1f3,0xffe1e6,0xd592a2,0x502032,0x6d011c,0xc7031c,true};
    static const Colors lagoon{
        0x041c20,0x082729,0x020d11,0x0e625e,0x53f2cd,0xb5ffe9,
        0xf0fffa,0xbce5dc,0x8fbdb8,0x255454,0x0b615d,0x13b9a3};
    static const Colors ember{
        0x271007,0x32190b,0x110804,0x8b3d1a,0xff9851,0xffdfb8,
        0xfff7eb,0xe8cfbb,0xccaa90,0x6b432c,0x863e1b,0xe16115};
    static const Colors cobalt{
        0x060d2d,0x0d1644,0x030517,0x132daf,0x829fff,0xc8d8ff,
        0xf3f6ff,0xc2ceff,0x99aae2,0x304787,0x233d9c,0x335cff};
    static const Colors rose{
        0x250c24,0x341131,0x140617,0x84266e,0xff8dea,0xffcaf5,
        0xfff4fe,0xf1cdeb,0xd6a2c9,0x70335a,0x8f1d68,0xd52ba0};
    static const Colors lime{
        0x111809,0x1a250b,0x070d04,0x405b0b,0xc0ef54,0xe6ffae,
        0xf7ffeb,0xdceab5,0xadc48e,0x44572c,0x4a6619,0x84b513};
    if(id=="lagoon")return lagoon;
    if(id=="ember")return ember;
    if(id=="cobalt")return cobalt;
    if(id=="rose")return rose;
    if(id=="lime")return lime;
    if(id=="graphite")return graphite;
    if(id=="wine")return wine;
    if(id=="violet")return violet;
    if(id=="blood")return red;
    return coal;
}
}
