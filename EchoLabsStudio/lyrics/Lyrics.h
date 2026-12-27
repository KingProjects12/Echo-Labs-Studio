#pragma once
#include "core/Project.h"
namespace cls {
QStringList tokens(const QString &text);
Line estimated(QString text,int start,int end,QString source,bool lock=false);
Line editLine(const Line &old,QString text,int start,int end);
Lines readSubs(const QString &path,int origin,int duration,int limit);
Lines combine(const Lines &old,Lines incoming,int duration,bool ignoreLocks=false);
Lines mergeSpeech(const Lines &old,const Lines &incoming,int start,int end,int duration);
Lines insertPhrase(const Project &project,QString phrase,int cursor);
Lines matchText(const QString &text,const Project &project,bool &aligned);
struct Piece { QString display; int start,end; int tint; };
QVector<Piece> code(const Line &line);
double reveal(const Piece &p,double ms,int speed);
int visibleCount(const Piece &p,double ms,int speed);
}
