#include <jni.h>
#include <string>
#include <bits/sysconf.h>
#include <jni.h>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <stdint.h>
#include <android/log.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include <linux/kernel-page-flags.h>
#include "jm.h"
#define ALOGE(...)
void* addr;
static int clear_refs(pid_t pid);
extern "C" JNIEXPORT jlong JNICALL
Java_com_celerybeef_detection_MainActivity_getAddress(
        JNIEnv* env,
        jobject /* this */) {
    // 对齐到页面大小
    long page = sysconf(_SC_PAGESIZE);
    addr = mmap(nullptr, page,
                      PROT_READ | PROT_WRITE,        // 可读可写
                      MAP_ANONYMOUS | MAP_PRIVATE,   // 匿名私有
                      -1, 0);
    if (addr == MAP_FAILED) {
        ALOGE("mmap failed: %s", strerror(errno));
        return 0;
    }
    usleep(100*1000);
    for (size_t i = 0; i < page; i += 4) {
        *(int*)((char*)addr + i) = 9999;  // 先按字节加偏移，再写 int
    }
    usleep(100*1000);
    if(clear_refs(getpid()) !=0 ){
        return (jlong)(uintptr_t)addr;
    }
    usleep(100*1000);
    // 返回指针值给 Java（注意强转）
    return (jlong)(uintptr_t)addr;
}
/* 向 /proc/<pid>/clear_refs 写入 "1\n" 清除 referenced/young */
static int clear_refs(pid_t pid) {
    char path[128];
    snprintf(path, sizeof(path), jm("/proc/%d/clear_refs"), pid);
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        ALOGE("celerybeef:%s","open clear_refs");
        return -1;
    }
    const char *cmd = jm("1\n");  /* 1: 清除该进程所有页的 referenced 标志 */
    ssize_t n = write(fd, cmd, strlen(cmd));
    if (n != (ssize_t)strlen(cmd)) {
        ALOGE("celerybeef:%s","write clear_refs");
        close(fd);
        return -1;
    }
    close(fd);
    return 0;
}
/*
 * 返回：
 *   >=0  : 目标地址所在 VMA 的 Referenced（单位：kB）
 *   -1   : 找不到对应的 VMA
 *   -2   : 文件/解析出错
 */
long check_referenced_vma(pid_t pid, unsigned long long addr)
{
    char path[64];
    snprintf(path, sizeof(path), jm("/proc/%d/smaps"), pid);
    FILE *fp = fopen(path, "r");
    if (!fp) return -2;

    char line[512];
    unsigned long long vma_start = 0, vma_end = 0;
    bool in_target = false;

    long referenced_kb = -1;

    while (fgets(line, sizeof(line), fp)) {
        // smaps 的每个 VMA 以一行类似下面的头开始：
        // 00400000-00452000 r-xp 00000000 08:02 131073  /bin/cat
        // 我们用扫描地址范围判断是否进入新 VMA
        unsigned long long s, e;
        // 只解析以 "hex-hex " 开头的行当作 VMA 头
        if (sscanf(line, jm("%llx-%llx"), &s, &e) == 2) {
            // 进入新 VMA，更新标志
            vma_start = s;
            vma_end   = e;
            in_target = (addr >= vma_start && addr < vma_end);
            continue;
        }

        if (in_target) {
            // 在目标 VMA 内，寻找 Referenced: x kB
            // 示例： "Referenced:           12 kB"

            if (strncmp(line, jm("Referenced:"), 4) == 0) {
                ALOGE("%s",line);
                long kb = -1;
                // 允许有可变空格
                if (sscanf(line, jm("Referenced:%ld"), &kb) == 1) {
                    referenced_kb = kb;
                    fclose(fp);
                    return referenced_kb; // 找到就返回
                }
            }
            // 注意：VMA 的条目以空行或下一段 VMA 头结束，我们在下一次遇到头时会自动退出 in_target
        }
    }

    fclose(fp);
    // 没遇到包含 addr 的 VMA 或没看到该 VMA 的 Referenced 行
    return (referenced_kb >= 0) ? referenced_kb : -1;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_celerybeef_detection_MainActivity_search( JNIEnv* env,
                                                                                 jobject /* this */){
    usleep(100*1000);
    long kb = check_referenced_vma(getpid(), (uint64_t)addr);
    if (kb > 0) {
        // 该 VMA 中有页被访问（以 kB 计），但注意是整段统计，不是单页
        return true ;
    }
    usleep(100*1000);
    //ALOGE("out_pfn:%lx",out_pfn);
    return false;
}