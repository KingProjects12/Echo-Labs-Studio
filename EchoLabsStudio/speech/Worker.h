#pragma once
#include "speech/Recognize.h"
namespace cls {
QJsonObject workerRequest(const Project &p,const QString &model);
Project parseWorkerRequest(const QJsonObject &request);
QJsonObject workerResult(const Speech &speech);
Speech parseWorkerResult(const QJsonObject &response,int duration);
}
