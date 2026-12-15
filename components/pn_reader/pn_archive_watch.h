// SPDX-License-Identifier: Apache-2.0
// 主机预取页只复用当前打开期间连续监视的身份。/ Reuse identity only across a continuously watched host open.
#pragma once
#if defined(__linux__) && !defined(ESP_PLATFORM) && !defined(PN_TEST_IMMUTABLE_FILE)
#include <poll.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>
#define PN_ARCHIVE_WATCH 1
typedef struct {
    int fd; ///< 每个已打开归档独立监听 / One descriptor per open archive
    bool active; ///< 未成功建立监视则沿用完整校验 / Retain full verification when unavailable
    struct stat opened; ///< 建立监视后的文件版本 / File generation after installing the watch
} pn_archive_watch_t;

static bool archive_same_generation(const struct stat *a,const struct stat *b){
    return a->st_dev==b->st_dev && a->st_ino==b->st_ino && a->st_size==b->st_size &&
           a->st_ctim.tv_sec==b->st_ctim.tv_sec && a->st_ctim.tv_nsec==b->st_ctim.tv_nsec &&
           a->st_mtim.tv_sec==b->st_mtim.tv_sec && a->st_mtim.tv_nsec==b->st_mtim.tv_nsec;
}
static void archive_watch_open(pn_archive_watch_t *w,const pn_text_file_t *file){
    int fd=inotify_init1(IN_NONBLOCK|IN_CLOEXEC);
    if(fd<0)return;
    struct stat path;
    char target[48];
    snprintf(target,sizeof target,"/proc/self/fd/%d",fileno(file->handle));
    // 先订阅再取快照，确认路径与实际读取句柄指向同一对象。/ Subscribe before snapshotting and compare path with the read handle.
    if(inotify_add_watch(fd,target,IN_MODIFY|IN_CLOSE_WRITE|IN_ATTRIB|IN_MOVE_SELF|IN_DELETE_SELF)<0 ||
       fstat(fileno(file->handle),&w->opened) || stat(file->path,&path) ||
       !archive_same_generation(&w->opened,&path) || (uint64_t)path.st_size!=file->size){
        close(fd);
        return;
    }
    w->fd=fd;
    w->active=true;
}
static pn_status_t archive_watch_check(const pn_archive_watch_t *w,const pn_text_file_t *file){
    struct stat handle,path;
    if(!file->handle || fstat(fileno(file->handle),&handle) || stat(file->path,&path) ||
       !archive_same_generation(&w->opened,&handle) || !archive_same_generation(&handle,&path))return PN_STALE_JOB;
    // 不消费事件。修改、队列溢出、监听失效均冻结旧会话，直至重新打开。
    // Leave events pending. Writes, overflow and watch loss invalidate this generation until reopen.
    struct pollfd probe={.fd=w->fd,.events=POLLIN};
    return poll(&probe,1,0)==0?PN_OK:PN_STALE_JOB;
}
#endif
