/*
 * ddk_brand.h
 * ------------------------------------------------------------------
 * Daniel Deeplimbo-k x64 品牌信息头文件（内核驱动 与 用户态程序 共用）
 * ------------------------------------------------------------------
 */

#ifndef DDK_BRAND_H
#define DDK_BRAND_H

/* 总品牌 */
#define DDK_BRAND_NAME     L"Daniel Deeplimbo-k x64"
#define DDK_BRAND_VERSION  L"1.0.9"
#define DDK_BRAND_AUTHOR   L"Daniel"

/* ---------------- GPU (显卡) ---------------- */
#define DDK_GPU_MODEL        L"Dance deep dfs1"
#define DDK_GPU_SUB_1        L"Dance Guitar1"
#define DDK_GPU_SUB_2        L"Dance Guitar1-K"
#define DDK_GPU_DRIVER_NAME  L"Dance deep dfs1 GPU Driver"

/* ---------------- CPU (处理器) ---------------- */
#define DDK_CPU_MODEL_1      L"Dance deep R1-680"
#define DDK_CPU_MODEL_2      L"Dance deep R1-778G"
#define DDK_CPU_MODEL_COMBINED L"Dance deep R1-680 / R1-778G"
#define DDK_CPU_DRIVER_NAME  L"Dance deep R1 CPU Driver"

/* ---------------- 网卡 (Network) ---------------- */
#define DDK_NET_MODEL        L"Dance deep dsi r1"
#define DDK_NET_DRIVER_NAME  L"dsi r1 Network Driver"

/* ---------------- 后台进程 / 服务 ---------------- */
#define DDK_SYSSYS_EXE       L"systemsys.exe"
#define DDK_SYSSERVICE_DISPLAY L"System Sys Service (Daniel Deeplimbo-k x64)"

#endif /* DDK_BRAND_H */
