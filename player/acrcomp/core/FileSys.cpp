// FileSys.cpp – procházení adresářů a čtení souborů (FileSys.h).

#include "core/FileSys.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace acr {
namespace fs {

// --- Připojené svazky ---------------------------------------------------------

namespace {

struct Mount {
  std::string prefix;   // "PC:"
  std::string label;
  Volume *    volume = nullptr;
};

Mount        s_mounts[MaxMounts];
const char * s_lastError = nullptr;
const char * s_lastHint = nullptr;

void setError(const Volume * v)   // nullptr = bez chyby
{
  s_lastError = v ? v->error() : nullptr;
  s_lastHint = v ? v->errorHint() : nullptr;
}

// Svazek cesty a cesta uvnitř něj ("PC:/a/b" -> "a/b"). nullptr = místní.
Volume * findVolume(const std::string & path, std::string * inner = nullptr)
{
  for (const Mount & m : s_mounts) {
    if (!m.volume || path.compare(0, m.prefix.size(), m.prefix) != 0)
      continue;
    if (inner) {
      size_t i = m.prefix.size();
      while (i < path.size() && (path[i] == '/' || path[i] == '\\'))
        ++i;
      *inner = path.substr(i);
    }
    return m.volume;
  }
  return nullptr;
}

// Délka kořene svazku v cestě ("PC:/" = 4), 0 = cesta není ze svazku.
size_t mountRootLength(const std::string & path)
{
  for (const Mount & m : s_mounts)
    if (m.volume && path.compare(0, m.prefix.size(), m.prefix) == 0)
      return m.prefix.size() + 1;
  return 0;
}

} // namespace

bool mount(const char * prefix, const char * label, Volume * volume)
{
  unmount(prefix);
  for (Mount & m : s_mounts)
    if (!m.volume) {
      m.prefix = prefix;
      m.label = label ? label : prefix;
      m.volume = volume;
      return true;
    }
  return false;
}

void unmount(const char * prefix)
{
  for (Mount & m : s_mounts)
    if (m.volume && m.prefix == prefix) {
      m.volume = nullptr;
      m.prefix.clear();
    }
}

bool isMounted(const std::string & path)
{
  return findVolume(path) != nullptr;
}

const char * lastError()
{
  return s_lastError;
}

const char * lastErrorHint()
{
  return s_lastHint;
}

#ifdef _WIN32

namespace {

std::wstring wide(const std::string & s)
{
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int) s.size(), nullptr, 0);
  std::wstring out((size_t) n, L'\0');
  if (n > 0)
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int) s.size(), &out[0], n);
  return out;
}

std::string utf8(const wchar_t * s)
{
  const int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr);
  std::string out((size_t) (n > 0 ? n - 1 : 0), '\0');
  if (n > 1)
    WideCharToMultiByte(CP_UTF8, 0, s, -1, &out[0], n, nullptr, nullptr);
  return out;
}

} // namespace

static bool localListDir(const std::string & dir, bool (*cb)(const DirEntry &, void *), void * ctx)
{
  WIN32_FIND_DATAW fd;
  HANDLE h = FindFirstFileW(wide(join(dir, "*")).c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE)
    return false;
  do {
    if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
      continue;
    if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))
      continue;
    DirEntry e;
    e.name = utf8(fd.cFileName);
    e.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    e.size = ((uint64_t) fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
    if (!cb(e, ctx))
      break;
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  return true;
}

static FILE * openFile(const std::string & path, const wchar_t * mode)
{
  FILE * f = nullptr;
  if (_wfopen_s(&f, wide(path).c_str(), mode) != 0)
    return nullptr;
  return f;
}

static FILE * openRead(const std::string & path)  { return openFile(path, L"rb"); }
static FILE * openWrite(const std::string & path) { return openFile(path, L"wb"); }
static bool makeDirImpl(const std::string & path)
{
  return CreateDirectoryW(wide(path).c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

static bool removeImpl(const std::string & path) { return DeleteFileW(wide(path).c_str()) != 0; }
static bool removeDirImpl(const std::string & path) { return RemoveDirectoryW(wide(path).c_str()) != 0; }
static bool renameImpl(const std::string & from, const std::string & to)
{
  return MoveFileW(wide(from).c_str(), wide(to).c_str()) != 0;
}

static void localRoots(std::vector<Root> & out)
{
  const DWORD drives = GetLogicalDrives();
  for (int i = 0; i < 26; ++i)
    if (drives & (1u << i)) {
      Root r;
      r.path = std::string(1, (char) ('A' + i)) + ":\\";
      r.label = std::string(1, (char) ('A' + i)) + ": disk";
      out.push_back(r);
    }
}

std::string currentDir()
{
  wchar_t buf[MAX_PATH];
  const DWORD n = GetCurrentDirectoryW(MAX_PATH, buf);
  return n > 0 && n < MAX_PATH ? utf8(buf) : std::string(".");
}

std::string programDir()
{
  wchar_t buf[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
  return n > 0 && n < MAX_PATH ? parent(utf8(std::wstring(buf, n).c_str())) : std::string();
}

#else

static bool localListDir(const std::string & dir, bool (*cb)(const DirEntry &, void *), void * ctx)
{
  DIR * d = opendir(dir.c_str());
  if (!d)
    return false;
  while (struct dirent * de = readdir(d)) {
    if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
      continue;
    DirEntry e;
    e.name = de->d_name;
    struct stat st;
    if (stat(join(dir, e.name).c_str(), &st) == 0) {
      e.isDir = S_ISDIR(st.st_mode);
      e.size = (uint64_t) st.st_size;
    }
    if (!cb(e, ctx))
      break;
  }
  closedir(d);
  return true;
}

static FILE * openRead(const std::string & path)
{
  return fopen(path.c_str(), "rb");
}

static bool makeDirImpl(const std::string & path)
{
  struct stat st;
  return mkdir(path.c_str(), 0777) == 0 || (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode));
}

static bool removeImpl(const std::string & path) { return unlink(path.c_str()) == 0; }
static bool removeDirImpl(const std::string & path) { return rmdir(path.c_str()) == 0; }
static bool renameImpl(const std::string & from, const std::string & to)
{
  return rename(from.c_str(), to.c_str()) == 0;
}

static FILE * openWrite(const std::string & path)
{
  return fopen(path.c_str(), "wb");
}

static void localRoots(std::vector<Root> & out)
{
  // SD karta (ESP32: VFS /sd), jen když je připojená
  if (DIR * d = opendir("/sd")) {
    closedir(d);
    Root r;
    r.path = "/sd";
    r.label = "SD card";
    out.push_back(r);
  }
}

std::string currentDir()
{
  char buf[256];
  return getcwd(buf, sizeof(buf)) ? std::string(buf) : std::string("/");
}

std::string programDir()
{
  return std::string();
}

#endif

bool listDirImpl(const std::string & dir, bool (*cb)(const DirEntry &, void *), void * ctx)
{
  setError(nullptr);
  std::string inner;
  if (Volume * v = findVolume(dir, &inner)) {
    const bool ok = v->listDir(inner, cb, ctx);
    if (!ok)
      setError(v);
    return ok;
  }
  return localListDir(dir, cb, ctx);
}

std::vector<Root> roots()
{
  std::vector<Root> out;
  localRoots(out);
  for (const Mount & m : s_mounts)
    if (m.volume) {
      Root r;
      r.path = m.prefix + "/";
      r.label = m.label;
      out.push_back(r);
    }
  return out;
}

bool readFile(const std::string & path, std::vector<uint8_t> & data, size_t maxSize,
              const Progress & progress)
{
  setError(nullptr);
  std::string inner;
  if (Volume * v = findVolume(path, &inner)) {
    const bool ok = v->readFile(inner, data, maxSize, progress);
    if (!ok)
      setError(v);
    return ok;
  }
  FILE * f = openRead(path);
  if (!f)
    return false;
  data.clear();
  uint8_t buf[4096];
  size_t n;
  bool ok = true;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
    if (data.size() + n > maxSize) {
      ok = false;
      break;
    }
    data.insert(data.end(), buf, buf + n);
  }
  if (ferror(f))
    ok = false;
  fclose(f);
  return ok;
}

bool Volume::readRange(const std::string & path, uint32_t offset, uint32_t count,
                       std::vector<uint8_t> & out, uint32_t & fileSize)
{
  std::vector<uint8_t> all;
  if (!readFile(path, all, 16u * 1024 * 1024, Progress()))
    return false;
  fileSize = (uint32_t) all.size();
  out.clear();
  if (offset < all.size()) {
    const size_t n = count < all.size() - offset ? count : all.size() - offset;
    out.assign(all.begin() + offset, all.begin() + offset + n);
  }
  return true;
}

FILE * openReadLocal(const std::string & path)
{
  if (findVolume(path, nullptr))
    return nullptr;
  return openRead(path);
}

FILE * openWriteLocal(const std::string & path)
{
  if (findVolume(path, nullptr))
    return nullptr;
  return openWrite(path);
}

bool makeDirLocal(const std::string & path)
{
  if (findVolume(path, nullptr))
    return false;
  return makeDirImpl(path);
}

bool removeLocal(const std::string & path)
{
  return !findVolume(path, nullptr) && removeImpl(path);
}

bool removeDirLocal(const std::string & path)
{
  return !findVolume(path, nullptr) && removeDirImpl(path);
}

bool renameLocal(const std::string & from, const std::string & to)
{
  return !findVolume(from, nullptr) && !findVolume(to, nullptr) && renameImpl(from, to);
}

bool readRange(const std::string & path, uint32_t offset, uint32_t count,
               std::vector<uint8_t> & out, uint32_t & fileSize)
{
  setError(nullptr);
  std::string inner;
  if (Volume * v = findVolume(path, &inner)) {
    const bool ok = v->readRange(inner, offset, count, out, fileSize);
    if (!ok)
      setError(v);
    return ok;
  }
  FILE * f = openRead(path);
  if (!f)
    return false;
  bool ok = fseek(f, 0, SEEK_END) == 0;
  const long size = ok ? ftell(f) : -1;
  ok = ok && size >= 0;
  out.clear();
  if (ok) {
    fileSize = (uint32_t) size;
    if (offset < fileSize) {
      const uint32_t n = count < fileSize - offset ? count : fileSize - offset;
      out.resize(n);
      ok = fseek(f, (long) offset, SEEK_SET) == 0 && fread(out.data(), 1, n, f) == n;
    }
  }
  fclose(f);
  return ok;
}

bool writeFile(const std::string & path, const void * data, size_t size,
               const Progress & progress)
{
  setError(nullptr);
  std::string inner;
  if (Volume * v = findVolume(path, &inner)) {
    const bool ok = v->writeFile(inner, data, size, progress);
    if (!ok)
      setError(v);
    return ok;
  }
  FILE * f = openWrite(path);
  if (!f)
    return false;
  const bool ok = size == 0 || fwrite(data, 1, size, f) == size;
  return fclose(f) == 0 && ok;
}

Writer::Writer(const std::string & path, uint32_t total, const Progress & progress)
  : m_total(total), m_progress(progress)
{
  setError(nullptr);
  m_volume = findVolume(path, &m_inner);
  if (!m_volume) {
    m_file = openWrite(path);
    m_ok = m_file != nullptr;
  }
}

Writer::~Writer()
{
  if (m_file)
    fclose(m_file);
}

bool Writer::write(const void * data, size_t size)
{
  if (!m_ok || size == 0)
    return m_ok;
  if (m_volume) {
    m_ok = m_volume->writeRange(m_inner, m_size, data, size);
    if (!m_ok)
      setError(m_volume);
  } else {
    m_ok = m_file && fwrite(data, 1, size, m_file) == size;
  }
  if (m_ok) {
    m_size += (uint32_t) size;
    if (m_progress)
      m_progress(m_size, m_total);
  }
  return m_ok;
}

bool Writer::close()
{
  if (m_file) {
    m_ok = fclose(m_file) == 0 && m_ok;
    m_file = nullptr;
  }
  return m_ok;
}

static bool isSeparator(char c)
{
  return c == '/' || c == '\\';
}

std::string join(const std::string & dir, const std::string & name)
{
  if (dir.empty())
    return name;
  if (isSeparator(dir.back()))
    return dir + name;
  return dir + (mountRootLength(dir) ? '/' : PathSeparator) + name;
}

std::string parent(const std::string & dir)
{
  if (const size_t root = mountRootLength(dir)) {   // "PC:/a/b" -> "PC:/a" -> "PC:/"
    std::string d = dir;
    while (d.size() > root && isSeparator(d.back()))
      d.pop_back();
    if (d.size() <= root)
      return d.substr(0, root - 1) + "/";
    const size_t slash = d.find_last_of("/\\");
    return slash < root ? d.substr(0, root - 1) + "/" : d.substr(0, slash);
  }
  std::string d = dir;
  while (d.size() > 1 && isSeparator(d.back()))
    d.pop_back();
  const size_t slash = d.find_last_of("/\\");
  if (slash == std::string::npos)
    return dir;
#ifdef _WIN32
  if (slash == 2 && d[1] == ':')        // "C:\a" -> "C:\"
    return d.substr(0, 3);
  if (d.size() <= 3 && d[1] == ':')     // "C:\" je kořen
    return d;
#endif
  if (slash == 0)                        // "/a" -> "/"
    return d.substr(0, 1);
  return d.substr(0, slash);
}

std::string fileName(const std::string & path)
{
  const size_t slash = path.find_last_of("/\\");
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

bool matchesExtensions(const std::string & name, const char * exts)
{
  if (!exts || !*exts)
    return true;
  const size_t dot = name.find_last_of('.');
  if (dot == std::string::npos)
    return false;
  const std::string ext = name.substr(dot + 1);
  const char * p = exts;
  while (*p) {
    const char * end = strchr(p, ';');
    const size_t n = end ? (size_t) (end - p) : strlen(p);
    if (n == ext.size()) {
      bool same = true;
      for (size_t i = 0; i < n && same; ++i) {
        char a = p[i], b = ext[i];
        if (a >= 'a' && a <= 'z') a = (char) (a - 32);
        if (b >= 'a' && b <= 'z') b = (char) (b - 32);
        same = a == b;
      }
      if (same)
        return true;
    }
    if (!end)
      break;
    p = end + 1;
  }
  return false;
}

} // namespace fs
} // namespace acr
