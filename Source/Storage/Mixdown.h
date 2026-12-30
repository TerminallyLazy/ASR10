#pragma once
#include "Engine/Bank.h"
namespace asr {
// Offline mixdown streams directly to disk, without changing live transport.
void bounce(Bank bank,const QString &path,int pair=-1,int tailSeconds=3);
}
