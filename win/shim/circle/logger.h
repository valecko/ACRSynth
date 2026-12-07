// ACRSynth for Windows: Circle's logger (writes to ACRSynth.log next to the EXE).
#ifndef _circle_logger_h
#define _circle_logger_h

enum TLogSeverity
{
	LogPanic,
	LogError,
	LogWarning,
	LogNotice,
	LogDebug
};

class CLogger
{
public:
	static CLogger* Get();
	void Write(const char* pSource, TLogSeverity Severity, const char* pMessage, ...) __attribute__((format(printf, 4, 5)));
};

#define LOGMODULE(name) static const char From[] = name
#define LOGPANIC(...) CLogger::Get()->Write(From, LogPanic, __VA_ARGS__)
#define LOGERR(...) CLogger::Get()->Write(From, LogError, __VA_ARGS__)
#define LOGWARN(...) CLogger::Get()->Write(From, LogWarning, __VA_ARGS__)
#define LOGNOTE(...) CLogger::Get()->Write(From, LogNotice, __VA_ARGS__)
#define LOGDBG(...) CLogger::Get()->Write(From, LogDebug, __VA_ARGS__)

#endif
