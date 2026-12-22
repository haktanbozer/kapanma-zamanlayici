#!/bin/sh
# exe'nin, XP'de bulunmayan bilinen işlevleri içe aktarmadığını denetler.
i686-w64-mingw32-objdump -p "$1" > "$1.imports" || exit 2
if grep -E 'GetTickCount64|ConditionVariable|SRWLock|GetThreadId$|InitOnce|InitializeCriticalSectionEx|CreateFile2|GetSystemTimePrecise|FlsAlloc|SetProcessDPIAware|api-ms-win|ucrtbase|libgcc|libstdc|libwinpthread' "$1.imports"; then
  echo "HATA: yukarıdakiler XP'de yok"; exit 1
fi
grep -q 'MajorSubsystemVersion.*5' "$1.imports" || { echo "HATA: alt sistem sürümü 5 değil"; exit 1; }
echo "XP içe aktarma denetimi geçti"
