#include <stddef.h>

#include "systems/club/access/tokencheck/tests/tkfx_tokens.h"

const char *const tkfx_text_email_array[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOlsiYW5hQGV4YW1wbGUub3JnIl0sImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.Q"
    "kcWMp-rY7XQ246H6qsfheRLJ5hQSfRT39dzPnPuK2Dj3hEXf7ojrX22aKJsa7cZTQzO4ypbreZwwksG2tx5MKUj7woy1d91S3zXu"
    "kGUpw7_CAx5kqgpfPB_tQA25_yCfznVyyPf1GUONN0X1Ryy3a8EtKk1gHBh-PBaDK0_-l1QhoOje4illN7vvXh3DVesnQ9GsRUiW"
    "HehvISpluH1-K8FHixJZJyiLzDGG3XuLZWpyK4DCJsbNkn9Nlp8M3cZCdiDdeML4Iw-AoRumbhuZOFg_LDKaFRRrI_BRExkXinIY"
    "Idk8pRt1j4zG1PLNckjMtR4NTSgGa2nl0az8MVCDg",
    NULL,
};
const char *const tkfx_text_email_255[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh"
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh"
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh"
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlh"
    "dCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6"
    "IjZiMWQwYzJlIn0.KutDupNI-_o7dJ4MjQSQ3RP0kNtsIVCsk8w082mwPRRRZ-IfNKWpcMzh4jlEqVSZm_4-oS8DsNWc2IKSaBy8"
    "2a0b5Dq-0DUqmAdSbHMyldk36sf3ZKzznj1RWnDTPLbLTnty93Y9d1P-ooUz9Xg0jfI8o_BrEDOBiFRun-VXearSw3glhSosL3jW"
    "q9x94EplbtNOCgcrYKfjfwjglvX226zwpfjRyx32YpwmZf78wy1Z7tFi8W4gFxNmqUIoU4d5ZTiaFR1brcRE2JY6LgxF66OsLXhL"
    "jg7XjK6pzWbvOAvHQt_EVJfaMjx7BvzTCgYWGjAaCxVj8ro578lOSxtjTw",
    NULL,
};
const char *const tkfx_text_email_empty[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiIiLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9j"
    "bHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.fOLBVg2apX1aWGO-7IqeVqft"
    "23IesaM4SKnFkXI0_1KUGRkDs8lh7rFqI85ZjmqKaPGM58_cIjImA-QgAbxvMUQkXN1wsFB6etCT1T0NaHgMwZtsFjSa2g90a2kg"
    "WH5BFmSZWN54TP-2KfnuQRcY8u4_Gs9MHUC0yKqaGcp9VvEuMrMESWYJA1nWH8dY3BsLIbBGKvELDKzo8uvJKnXPjvGs2g4evpY5"
    "d6eUzQJYSZTeHdRZVMkTt5Q7NjxKBli7jMwf6I8e14OMqe5SoYQSA-iEzYHU3w_9mXAMVdy7J1dTeZLapq-tqF4xlWFw63bEvoWk"
    "0cRwd5MyfD4q4HrTvw",
    NULL,
};
const char *const tkfx_text_email_space[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmEgQGV4YW1wbGUub3JnIiwiZXhwIjoxNzY0OTY1NDAwLCJpYXQiOjE3NjQ5NjQ4MDAs"
    "ImlzcyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.OFK"
    "SRPIgBwVoQiYjqrhBSxRZXuGvqqyGpsp--IqGqDYuuvTuE7O6uk2EZOjBE_cKoM3j-36vNTEddQqVxHAdBD1XzYyiVRDNC42mXqX"
    "MgRjFAThZsUj4-iZM0yXcLU9UFzZId7K9Gaz5O3A4pMsc9vFSldqhGiA2QhkUTKWzq1vW4rBKgIeLjpuJ7KtHxGWBuOHh89EOKCC"
    "SYzFc9K7y7zlSyhXRHmSdibZ3qOekVDRD4V0uKrC1PL1Op2Av3831MKkY5I0QyD2H1-gOC8DvXxZFfiWPaqvQ7Mkw9oFfQyahzfv"
    "35pRetQUoqrtXtCtkN8D7F8PphltPmiXTMWDZhQ",
    NULL,
};
const char *const tkfx_text_email_no_at[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmEuZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.Gumw"
    "bbXzQ8Aa6EKeg-wKlTyecm35RJdN8EqiFktAHraERZS-F_drGwxBtzpHlCQVtCy3qJ2k17Adj49DIDdFzfAz-QdHXgaWup6KdVdI"
    "77aIkfGaW8Kn3ySudvotW3d4wALfbxXoM-qvcMZmKt5RTLt-RKkhuPbEF4MHguOvzrp3XTpC32UWeowm43ryg2_BscQ66ghYbGfl"
    "0id9qaZNPuAJzcaQl_1NGvpgg-89jaHMC-DEfV8fjfoSwC9KLRXPWMogHqLUnAZba4OeYOmB4DBmeBjr77Zb5Mx5peStMUZhVDIt"
    "KBVDGeaDUKEH-4VBA-GzdTgoWhFoXlpMJMFoiw",
    NULL,
};
const char *const tkfx_text_email_nul[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFcdTAwMDBAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2"
    "NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJl"
    "In0.qQtGsabp1szJrwp5fdAW1qu9_lx76yr7tGbAmWZR3J83qAMZkq9bOemXHBFZXzdOvsFvqzkU8JbjveU0MpPQvY5JvUYzJJqQ"
    "C-f0hsg6nWnqqUpt8Tu4y5dr7dD41jChkEr10QJ3swSvtyvQXkaq_ptopbWd2ZRSzcJYBYQzf-0NU_6pZWTuDJ-G7NlN4OYHKQK4"
    "RQ8QIxyb0dxtEAdkxuNbwbcnlLh_Qja-Yz-NFPuAOM8fHmECtXyeYRqs7IEKICKpKbfkvKNDfj2k22h5s2-KIuOb0hCof1adSIoM"
    "zfQpKbphp76MT6a1TghVHSDvK_4Kd1KDK4tcWqXow2MCtg",
    NULL,
};
const char *const tkfx_text_email_del[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFcdTAwN2ZAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2"
    "NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJl"
    "In0.pwHY85A0BOHL4omSN53DQ7qJONixvPy4taSlucqqW9_KBrw510oMSuES0N0LhpsMR0E9qHsxJ5aiOoCqs75nyZTt1pk_yNK1"
    "E67fQUFZrBtruWBM6QeXLp03XKZw8Mgwh-5yKO-xLfSg48ju9E_0DlFv3FTrz1IifEMXy1UZ89KNmr6dnk44x96bVRlPiolDUGer"
    "FrNNtNvwxSd5bqGgJUkJiU1DWqrNnv9jcboBZwZESrRwEctkhxKOUONJsLBNcAiJshiekbJo0-8WAr90qcbv9lrbT4LTlj9CKOY4"
    "HqRwAfDP5I7KYJn0XlIppTtoY5M9XbCcnsoz5Mk4Iz8ufg",
    NULL,
};
const char *const tkfx_text_email_tab[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFcdEBleGFtcGxlLm9yZyIsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.q"
    "RJBIj0j5mArSkEiaA4arsUptDcGGRvAcXrZk8Xco7KCgAfBV_op2lNsgMoUUw_fkVt33peGokfMyknHpYE0pGWGmN15Qq9g2RV0S"
    "9Z3VC-PywnYlq8t04_JutaJSCp6F9GIYfgcjyybr6XfTVsC4kZfRPbgnTNG8XvUkyzpovsUC3lSD93hbjIliugKvy6Xk0ZnKEIoD"
    "dXUczWjZoZAYyGRiPsIQYmQdL-K5qixsgc8ttpm1XCXYnN9imYllN2hV4tSdnCGvPq2_Rzrf3UdIr4X9C_BiZdJ1aXaq_Hoy1124"
    "9Kc5dCYtSCZlmOBgV3j9tI_ct0bIM-PcE5V84vU7g",
    NULL,
};
