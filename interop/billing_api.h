#pragma once
#include <stdint.h>
#ifdef _WIN32
#ifdef BILLING_EXPORT
#define API __declspec(dllexport)
#else
#define API __declspec(dllimport)
#endif
#else
#define API
#endif
#ifdef __cplusplus
extern "C"
{
#endif
    // Контекст принадлежит вызывающему. Строки UTF-8. Табличные значения копируются
    // получателем до возврата из функции обратного вызова.
    typedef struct BillingHandle BillingHandle;
    typedef void (*ReceiveRow)(int count, const char* const* values);
    API BillingHandle* billing_open(const char* path);
    API void billing_close(BillingHandle* handle);
    API const char* billing_error(void);
    API int billing_rows(BillingHandle*, int table, const char* from, const char* to, ReceiveRow);
    API int billing_tariff(BillingHandle*, int id, const char* name, int speed, int64_t rate, int kind,
                           int archived);
    API int billing_person(BillingHandle*, const char* account, const char* name, int tariff,
                           const char* phone, const char* address, int edit);
    API int billing_pay(BillingHandle*, const char* account, int64_t amount, const char* method);
    API int billing_charge(BillingHandle*, const char* account, const char* date, int volume, int id,
                           const char* name, int64_t rate, int kind);
    API int billing_preview(int kind, int64_t rate, int volume, int64_t* result);
    API int billing_batch(BillingHandle*, const char* date, int* count);
    API int billing_csv(BillingHandle*, const char* from, const char* to, const char* path);
#ifdef __cplusplus
}
#endif
