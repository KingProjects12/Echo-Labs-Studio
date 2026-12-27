#pragma once
#include "core/Releases.h"
#include "core/Jobs.h"
namespace cls {
QString safeUpdateEntry(const QString &name,const QString &version);
QString extractUpdate(const QString &archive,const QString &target,const QString &version,const Job &job={});
QString downloadUpdate(const ReleaseInfo &release,const QString &directory,const Job &job={});
}
