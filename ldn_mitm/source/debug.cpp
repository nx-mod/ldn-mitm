/*
 * Copyright (c) 2018 Atmosphère-NX
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms and conditions of the GNU General Public License,
 * version 2, as published by the Free Software Foundation.
 *
 * This program is distributed in the hope it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "debug.hpp"

const size_t TlsBackupSize = 0x100;

static std::atomic_bool g_logging_enabled = false;
#define BACKUP_TLS() u8 _tls_backup[TlsBackupSize];memcpy(_tls_backup, armGetTls(), TlsBackupSize);
#define RESTORE_TLS() memcpy(armGetTls(), _tls_backup, TlsBackupSize);

#define MIN(a, b) (((a) > (b)) ? (b) : (a))

namespace {
    // Separate from the log file itself (sdmc:/ldn_mitm.log): that file is
    // only ever created/written while logging is ON, so it can't also record
    // "logging was turned OFF" -- and it gets deleted/rotated by users during
    // testing (confirmed elsewhere this project: FTP-deleting the log file
    // mid-session is a normal part of the test loop), which must not lose
    // the setting. A tiny standalone flag file survives both.
    constexpr const char LoggingFlagPath[] = "sdmc:/ldn_mitm_logging.flag";

    bool ReadPersistedLoggingSetting(bool &out_enabled) {
        ams::fs::FileHandle file;
        if (R_FAILED(ams::fs::OpenFile(std::addressof(file), LoggingFlagPath, ams::fs::OpenMode_Read)))
            return false;

        char buf[4] = {};
        size_t read = 0;
        ams::Result rc = ams::fs::ReadFile(std::addressof(read), file, 0, buf, sizeof(buf) - 1);
        ams::fs::CloseFile(file);
        if (R_FAILED(rc) || read == 0)
            return false;

        out_enabled = (buf[0] == '1');
        return true;
    }

    void PersistLoggingSetting(bool enabled) {
        const char *text = enabled ? "1" : "0";

        ams::Result rc = ams::fs::DeleteFile(LoggingFlagPath);
        AMS_UNUSED(rc);
        rc = ams::fs::CreateFile(LoggingFlagPath, 1);
        if (R_FAILED(rc))
            return;

        ams::fs::FileHandle file;
        rc = ams::fs::OpenFile(std::addressof(file), LoggingFlagPath, ams::fs::OpenMode_Write);
        if (R_SUCCEEDED(rc)) {
            ams::fs::WriteFile(file, 0, text, 1, ams::fs::WriteOption::Flush);
            ams::fs::CloseFile(file);
        }
    }
}

void LoadLoggingSetting()
{
    bool enabled = false;
    if (ReadPersistedLoggingSetting(enabled)) {
        g_logging_enabled = enabled;
    }
    // No persisted file yet (fresh install): keep the g_logging_enabled
    // default declared above.
}

ams::Result SetLogging(u32 enabled)
{
    g_logging_enabled = enabled;
    PersistLoggingSetting(g_logging_enabled);

    if (g_logging_enabled) {
        R_TRY(ams::log::Initialize());
    }

    R_SUCCEED();
}

ams::Result GetLogging(u32 *enabled)
{
    *enabled = g_logging_enabled;

    R_SUCCEED();
}

namespace ams::log
{
    namespace {
        constexpr const char LogFilePath[] = "sdmc:/ldn_mitm.log";
        fs::FileHandle LogFile;
        s64 LogOffset;

        os::Mutex g_file_log_lock(true);

        // Hardened 2026-08-23 after a live crash: with logging now persisted
        // ON by default (LoadLoggingSetting/PersistLoggingSetting above),
        // this fs path runs on every boot instead of only when someone
        // manually toggled the overlay's Logging switch mid-session -- and a
        // real fatal report (program_id=0x4200000000000010, StdAbortErrorDesc,
        // stack ending in fs::impl::FileServiceObjectAdapter::DoGetSize) showed
        // it can hit a transient filesystem failure (SD card contention, or
        // the log getting deleted/rotated out from under it -- the exact
        // scenario switch-lan-play-nx's own debug.cpp was already hardened
        // against). Every R_ABORT_UNLESS below used to kill the WHOLE
        // sysmodule -- and unlike switch-lan-play-nx, ldn_mitm dying takes
        // ALL LDN play down process-wide, for every game, until a reboot.
        // Logging is best-effort diagnostic infrastructure and must never be
        // allowed to do that; skip the line and keep running instead,
        // recreating the file if it's missing (ported verbatim from
        // switch-lan-play-nx/source/debug.cpp's OpenLogFileForAppend).
        Result OpenLogFileForAppend() {
            bool has_file;
            R_TRY(fs::HasFile(&has_file, LogFilePath));
            if (!has_file) {
                R_TRY(fs::CreateFile(LogFilePath, 0));
                LogOffset = 0;
            }
            R_TRY(fs::OpenFile(&LogFile, LogFilePath, fs::OpenMode_Write | fs::OpenMode_AllowAppend));
            R_SUCCEED();
        }
    }

    Result Initialize()
    {
        if (g_logging_enabled) {
            bool has_file;
            R_TRY(fs::HasFile(&has_file, LogFilePath));
            if (!has_file)
            {
                R_TRY(fs::CreateFile(LogFilePath, 0));
            }

            // Best-effort: a failure here just means LogOffset stays 0 and
            // the first real LogStr() call re-opens (and if needed
            // recreates) the file itself -- must not propagate up to the
            // R_ABORT_UNLESS(log::Initialize()) in ldnmitm_main.cpp's Main(),
            // which would abort the entire process over what is only ever
            // diagnostic logging.
            fs::FileHandle file;
            if (R_SUCCEEDED(fs::OpenFile(&file, LogFilePath, fs::OpenMode_Write | fs::OpenMode_AllowAppend))) {
                s64 size = 0;
                if (R_SUCCEEDED(GetFileSize(&size, file))) {
                    LogOffset = size;
                }
                fs::CloseFile(file);
            }
        }

        R_SUCCEED();
    }

    void Finalize()
    {
        fs::FlushFile(LogFile);
        fs::CloseFile(LogFile);
    }

    Result LogPrefix()
    {
        char buf[0x100];
        auto thread = os::GetCurrentThread();
        auto ts = os::GetSystemTick().ToTimeSpan();

        auto len = util::TSNPrintf(buf, sizeof(buf), "[ts: %6lums t: (%lu) %-22s p: %d/%d] ",
                                   ts.GetMilliSeconds(),
                                   os::GetThreadId(thread),
                                   os::GetThreadNamePointer(thread),
                                   os::GetThreadPriority(thread) + 28,
                                   os::GetThreadCurrentPriority(thread) + 28);

        R_TRY(fs::WriteFile(LogFile, LogOffset, buf, len, fs::WriteOption::None));
        LogOffset += len;
        R_SUCCEED();
    }

    void LogStr(const char *fmt, std::va_list args)
    {
        if (g_logging_enabled)
        {
            std::scoped_lock lk(g_file_log_lock);
            BACKUP_TLS();
            if (R_SUCCEEDED(OpenLogFileForAppend())) {
                if (R_SUCCEEDED(LogPrefix())) {
                    char buf[0x100];
                    int len = util::TVSNPrintf(buf, sizeof(buf), fmt, args);
                    if (R_SUCCEEDED(fs::WriteFile(LogFile, LogOffset, buf, len, fs::WriteOption::Flush))) {
                        LogOffset += len;
                    }
                }
                fs::CloseFile(LogFile);
            }
            RESTORE_TLS();
        }
    }

    void LogHexImpl(const void *data, int size)
    {
        if (g_logging_enabled)
        {
            u8 *dat = (u8 *)data;
            char buf[0x100];
            LogFormatImpl("Bin Log: %d (%p)\n", size, data);
            BACKUP_TLS();
            if (R_SUCCEEDED(OpenLogFileForAppend())) {
                for (int i = 0; i < size; i += 16)
                {
                    int s = MIN(size - i, 16);
                    buf[0] = 0;
                    for (int j = 0; j < s; j++)
                    {
                        sprintf(buf + strlen(buf), "%02x", dat[i + j]);
                    }
                    sprintf(buf + strlen(buf), "\n");
                    if (!R_SUCCEEDED(fs::WriteFile(LogFile, LogOffset, buf, strlen(buf), fs::WriteOption::Flush))) {
                        break;
                    }
                    LogOffset += strlen(buf);
                }
                fs::CloseFile(LogFile);
            }
            RESTORE_TLS();
        }
    }

    void LogFormatImpl(const char *fmt, ...)
    {
        std::va_list args;
        va_start(args, fmt);
        LogStr(fmt, args);
        va_end(args);
    }
}
