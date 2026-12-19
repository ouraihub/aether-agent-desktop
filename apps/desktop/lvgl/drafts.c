#include "shell.h"
#include "recovery.h"
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* Exactly one copied snapshot in flight. The main loop defers tab removal
 * until completion. Only the UI owner dereferences the originating tab. */
typedef struct DraftJob {
    HANDLE thread;
    Tab *origin;
    wchar_t key[64];
    char text[AETHER_MARKDOWN_BYTES];
    int32_t cursor;
    uint64_t change;
    bool remove;
    RecoveryResult result;
} DraftJob;

static HANDLE claim(const wchar_t *key)
{
    wchar_t name[100];
    if (wcslen(key) >= 64 || wcschr(key, L'\\') ||
        swprintf_s(name, _countof(name), L"Local\\VerseDraft-%ls", key) < 0) {
        return NULL;
    }
    HANDLE lease = CreateMutexW(NULL, FALSE, name);
    if (lease && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(lease);
        return NULL;
    }
    return lease;
}

static bool new_key(Tab *tab)
{
    GUID id;
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(&id, tab->draft_key, 64)) {
        return false;
    }
    tab->lease = claim(tab->draft_key);
    return tab->lease != NULL;
}

void draft_restore(VerseApp *app)
{
    uint64_t after = 0;
    RecoveryRecord record;
    while (app->count < TAB_COUNT) {
        RecoveryResult result = recovery_next(after, &record);
        if (result == RECOVERY_NOT_FOUND) {
            break;
        }
        if (result != RECOVERY_DONE) {
            MessageBoxW(app->window, L"部分恢复副本无法读取，已保留原副本。",
                        L"Verse", MB_ICONWARNING);
            break;
        }
        after = record.id;
        HANDLE lease = claim(record.key);
        if (!lease) {
            continue;
        }
        /* A different instance could have saved and closed during the scan. */
        RecoveryRecord confirmed;
        if (recovery_read(L"", record.key, &confirmed) != RECOVERY_DONE) {
            CloseHandle(lease);
            continue;
        }
        int count = app->count;
        create_tab(app, "恢复草稿", confirmed.text, READ_MODE);
        if (app->count == count) {
            CloseHandle(lease);
            break;
        }
        Tab *tab = app->tab;
        tab->lease = lease;
        tab->checkpoint = true;
        memcpy(tab->draft_key, confirmed.key, (wcslen(confirmed.key) + 1) * sizeof(wchar_t));
        tab->note->recovered = true;
        tab->note->history[0].cursor = confirmed.cursor;
        tab->note->history[0].anchor = confirmed.cursor;
        app->reveal = true;
    }
}

void draft_discard(VerseApp *app, Tab *tab)
{
    if (tab->checkpoint) {
        RecoveryResult result = recovery_remove(L"", tab->draft_key);
        if (result != RECOVERY_DONE && result != RECOVERY_NOT_FOUND) {
            MessageBoxW(app->window, L"无法删除恢复副本，下次启动可能再次出现。",
                        L"Verse", MB_ICONWARNING);
        }
        tab->checkpoint = false;
    }
    if (tab->lease) {
        CloseHandle(tab->lease);
        tab->lease = NULL;
    }
}

static unsigned __stdcall persist(void *data)
{
    DraftJob *job = data;
    job->result = job->remove ? recovery_remove(L"", job->key) :
                  recovery_write(L"", job->key, job->text, job->cursor);
    return 0;
}

static void failed(VerseApp *app, Tab *tab)
{
    tab->due = GetTickCount64() + 10000;
    lv_lock();
    if (app->tab && app->status) {
        lv_label_set_text(app->status, "恢复副本更新失败，请手动保存");
    }
    lv_unlock();
}

static bool complete(VerseApp *app)
{
    DraftJob *job = app->draft_job;
    if (!job) {
        return true;
    }
    if (WaitForSingleObject(job->thread, 0) != WAIT_OBJECT_0) {
        return false;
    }
    CloseHandle(job->thread);
    Tab *tab = job->origin;
    if (job->result == RECOVERY_DONE || (job->remove && job->result == RECOVERY_NOT_FOUND)) {
        tab->checkpoint = !job->remove;
        tab->saved_change = job->change;
        tab->due = 0;
    } else {
        failed(app, tab);
    }
    free(job);
    app->draft_job = NULL;
    return true;
}

static bool due(Tab *tab, uint64_t now)
{
    if (tab->due && now < tab->due) {
        return false;
    }
    bool dirty = aether_markdown_document_dirty(tab->note);
    if (tab->checkpoint == dirty && (!dirty || tab->saved_change == tab->note->change)) {
        tab->due = 0;
        return false;
    }
    if (!tab->due) {
        tab->due = now + (dirty ? 1500 : 0);
    }
    return now >= tab->due;
}

void draft_tick(VerseApp *app)
{
    if (!complete(app) || app->transition) {
        return;
    }
    uint64_t now = GetTickCount64();
    for (int i = 0; i < app->count; ++i) {
        Tab *tab = &app->tabs[i];
        lv_lock();
        if (!due(tab, now)) {
            lv_unlock();
            continue;
        }
        DraftJob *job = calloc(1, sizeof(*job));
        if (!job) {
            lv_unlock();
            failed(app, tab);
            return;
        }
        job->origin = tab;
        job->change = tab->note->change;
        job->remove = !aether_markdown_document_dirty(tab->note);
        if (!job->remove) {
            AetherMarkdownRevision *rev = &tab->note->history[
                tab->note->index];
            memcpy(job->text, rev->text, strlen(rev->text) + 1);
            job->cursor = tab == app->tab && app->editor ?
                (int32_t)lv_textarea_get_cursor_pos(app->editor) : rev->cursor;
        }
        lv_unlock();
        if (tab->lease || new_key(tab)) {
            memcpy(job->key, tab->draft_key, sizeof(job->key));
            job->thread = (HANDLE)_beginthreadex(NULL, 0, persist, job, 0, NULL);
        }
        if (job->thread) {
            app->draft_job = job;
        } else {
            free(job);
            failed(app, tab);
        }
        return;
    }
}
