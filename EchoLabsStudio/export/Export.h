#pragma once
#include "render/Scene.h"
namespace cls {
struct Movie {
    QString path,encoder,renderer;
    int frames=0;
    double videoSeconds=0,audioSeconds=0,levelDelta=0;
};
Movie exportClip(const Project &project,const QString &dir,const Job &job={});
Movie inspectMovie(const Project &p,const QString &file,const Job &job={});
}
