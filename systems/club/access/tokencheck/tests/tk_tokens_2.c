#include <stddef.h>

#include "systems/club/access/tokencheck/tests/tkfx_tokens.h"

const char *const tkfx_text_alg_missing[] = {
    "eyJraWQiOiI1YzFmMGU3YSIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSw"
    "iZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9"
    "jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.CYwLk7E7P0W7gKalpfBhEAe"
    "NwYg0OeymIQu3tr_kcLkIBdWiCex-WSTsABWvXS4jPtZz_0SkhzUlGtqxGzaT3_5xW3jJdKY6BwpfLga4PbhQ3Th2Fh_v68QUM_F"
    "gbIV2wnG8KmlmkTEw-LQtDbYVI9FHs4cVTY_C5D2M_AzXQCBM0t-TYe4aUEeXeTMbOULF_wm6z1QduKv3RvuI1ftMqGWN6lYl8rq"
    "KyUPj13MAYLGSDIF-csjwSeI9gnwhmu2iHqKjcFSqpyZ2bck9C-BYzVxPWVYS-Rv6NtI3SZZi9MOkjPQGjULMLuPLatuqyMLtK5T"
    "CCOFt39OD5Ftduv03eA",
    NULL,
};
const char *const tkfx_text_alg_number[] = {
    "eyJhbGciOjI1Niwia2lkIjoiNWMxZjBlN2EiLCJ0eXAiOiJKV1QifQ.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0Y"
    "zNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzI"
    "joiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.mfZUqeZEs"
    "mcelXrDrO_H0xKtJSLblnAXQ77O3JaPkXQLPhg6SZuCVW8i1n5WQXZYGlzUWv8cIjEj4p3zwFTNPFeJ1Aks2oTQ_Lr4Vqe21jO6O"
    "SN7i5820cb0bxU7sAY2rzshOzu3Wu1a9_QHKsRHKoXr6xYjAH19kwgRVnIQcYLP4JU1_RykCAxL3SbCyacQAB02YNm003xgkhapb"
    "wFs2izVd_2Vj7Pr16XHp5Z8AoewOZKqnP8otGeHJqMHq7_dWhw6Je0NDZ4Ht5fAEst6zHMypycX_-uelYO5VVN6wnbOJ9nUItmqY"
    "xGukesCq56O0meN_TIZqkx8DsGLEYUH4A",
    NULL,
};
const char *const tkfx_text_alg_array[] = {
    "eyJhbGciOlsiUlMyNTYiXSwia2lkIjoiNWMxZjBlN2EiLCJ0eXAiOiJKV1QifQ.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3O"
    "TZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwM"
    "CwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.M"
    "VBZMd4YkgiyotHooOlemAHHwN72sAKFachRgwhEpdhs03pkFQodc80PByF1F2thGzb3rO7qFwRYCz-cyHseDBHngN6zU3I94dLbR"
    "JyaYt8pfjOAlS6HXr_K_wlkSG4Mn6WhhgbJ0CFGG4klb9_Si-_qTxreu1s34ymymiJ0XTwI98lWsbnxZX2fOPQU4GDqqZEySvn2U"
    "wJS2aCAvldDZfanUGfMK6FIw8eXgURTIa-4o3OxgbPG8CYopnAJJ-mW8O6YXCftAXdrGmAt0cNi_7xg_qdHBJ_jGD9AeadX60rFA"
    "C0fAuP5gJkTiy6Ywy71by1hojShqn9Yrewj2p_R9Q",
    NULL,
};
const char *const tkfx_text_alg_null[] = {
    "eyJhbGciOm51bGwsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0"
    "YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNz"
    "IjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.Z1inVyOT"
    "2DEY5sW_HfHti-eB1xQW7-8l-tmgGEXbRoT8UfAJ3CWv7WBouE0Dpmzhm7QATXqCqcO8j_AVqc4CdrqfNyTXEDuQtywdG9b8474w"
    "pxfHp014IzaZbWNLVu0hXSjdwz8B7tVkptZWcCs6iypK83ju38q5jy0H84V1mk-QlkjxbG5Ha_3TON2fNF37j3vUSckCQQr6cw2h"
    "kTyKj86I8vaXipQ5QEf1xzOiBD7CIrYiP3AJMCPFlFOj7VXVfv1yNxHCuhIXjmPQZlY5IVBC3KPNEUZLcGdBZhCErmwfrLmXde8q"
    "s-hiLBKBeE7emu9sNIVqWWeGatBgPhxoLg",
    NULL,
};
const char *const tkfx_text_kid_missing[] = {
    "eyJhbGciOiJSUzI1NiIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1"
    "haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHV"
    "iLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.lP1Ei6EJSuLqlkJQhUY6M6UPwoM"
    "3yrsXsjd9wGrwW3HJcFkuZZ4lVR6AY58fTReJfqjEbu_6kPT6XLKxIq0faQDxmhuxsxVQwiJRNUq_j9Cf2tA1PN564V18FIli-Jc"
    "Q3csPQZYt3l7sjbwfZKn4wunImDDZ5F643g_k9jFruoIN2MCPKYkX0u_YO4p_5V7NPJm25beGJBunbsGe9sIyjcLk3cSSdBsRFeE"
    "GerS_cJh6KbVMgRNOmUYMNnk2VTcyfyOUSalDOXZLvzHYt_STB7kF9nthnyevjwmorkp-YbZxb1iwThsAXKj_ucTlimpWcI_z-MW"
    "EG4bS1TS0nQCNcA",
    NULL,
};
const char *const tkfx_text_kid_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIiwia2lkIjoiNWMxZjBlN2EifQ.eyJhdWQiOlsiMGYxZ"
    "TJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsI"
    "mlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1Y"
    "iI6IjZiMWQwYzJlIn0.FkNA-FZNDycjNg3Kh0GSvs3P71tko8ZdviyWsclAh6dSqdXUWClItiAyb5W7r1JoDL2j1nnAM4khB8FvJ"
    "POlxiZFHcKH5bhUYBmqkNTj4bmemx6lzpq5jiHeYsMZ2EcftXK7EG7DuefC62fDmt157pEwDrrMfCDPLJPO2S4OX4ShoAFe5Xd82"
    "BIN5H7Y_SDPa_LzwWOX6KLfI8dTb88PwSFJScSzUQWCeAmhrq8vK1Qo8RhiqAccet5uGAwJ3_S3GVzrvmf6llQTRBWLdSpdyTzV6"
    "a3mq_Rv3QwynKLgIdySCqbSq28YjUDHWzQciS3uTP4p0AzUPrhbMpY4EscnMQ",
    NULL,
};
const char *const tkfx_text_kid_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6NSwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUx"
    "ZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0"
    "cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.BqP9lTO9H5psybCN"
    "1lBOAMsoO9ruOZvTxg_NE7khezUNPEkh7dFXzmrrsMMDBHiA_FsaPLPh7y7AFPPugs4bHyoSAZy87xsf-HR9Rjf6_Ni29Nu67WtF"
    "n8iU4I-ZNCfo-hcN_paA__jwhbQpEeLsAo4_pWp5baATwMc1a1q_FlP7yJ3eJko_YTN-Z5_fMqFsTAg6lSyEyu8s2feuja5esoKn"
    "gkfy9mcRityo0-avGnyrkJCDPbfMBj-uNlwwS_vrKhgUFG_DcVyyAr2Q3p13gmjZYkecr7wClX-V_9iMac13talZvr0pPag_WrVQ"
    "na-f849cPsdNiDYRJB9C4-tbuA",
    NULL,
};
const char *const tkfx_text_kid_empty[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IiIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmU"
    "xZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR"
    "0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.C45vP1ICO3LG3kn"
    "Ka5XFO1jcXUS-VO-FWS4AUmuxyKBY4X_Ri5ECUeCnsqhy1LzMad2qqWUtLZ6iJgRVAvpCT5XE2xpnuCAry-FetDzStlXwXYTO64c"
    "LK_PM805eRqPDSy3hkSCkUzw_OR_GJHoWx5v2X_OiqHfGIiY2HN4n0PSKhRMb71mh0bhIQMaGj6kacQpKLGVNakkrVguqsEWJyIu"
    "jRm9zrjAXtU4csgjfHMRpwk3AlbS_ltWnifDwciT8f9zCS8qbYAEPfUlfsANLUZNhdsklqvMvs_E-WVSKFKgk5XBf_7dBPzXAm6v"
    "0jakTWijgp_ujx80R6Br7ULErrg",
    NULL,
};
const char *const tkfx_text_kid_space[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYgMGU3YSIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZ"
    "hNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCw"
    "iaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.jti"
    "XXY8BP4zB7wn8FPagLDiLL32DezOgY9V69ZVk7kAaNHloVPz6UHesE0VPrAWU-zDPm9cM8EkmCQq08fCXYk_4ynONwpiKSX7cS4J"
    "tP7RiydJL2NTnjlYibfiLvXTsm8Z6kKpPRdW-Jftu15ZBtfdSmAp29Wqmsa_gnIlqFmF30U-awgDRKjncsa9vZn4QiqnhlxJeoAQ"
    "ZkjKd4mVE3ONAJL67Yo0AH6WEC9vQ5z8qn7-R3HIu9_rIJOcCuYmdk2NfS0Cwj_joRY5xRqBr6KUqA1Ya288bgNNjyqG6n2lm8rT"
    "II1X2jj72qbAOMzzoKgZ1I9R6khlyg_I6xDBK7A",
    NULL,
};
const char *const tkfx_text_kid_129[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6ImsweHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4"
    "eHh4eHh4eC1-ISNrMHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHgtfiEj"
    "eCIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXh"
    "hbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXB"
    "sZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.jWxvtN5yEAf3nFv2ew66dPa9cw8wJBxtzjmz0m38aq5"
    "tNrG_F5mq2LBZyoIBkprY8UUJHAqa1pH7Y5nTN4Pr7_D2-esNHWdPznuu8x6SgVwnlkMlkFt2A929Cdg6yjDb7rgFNkUvdJH7k8b"
    "oGTUjzEYIsRlVCPnZ_HEETkoiqpNRAsB6LXhCjuLGww26AEN49rVvqsONLmsi-jKKIfepuVsJfE_gD52gMvLCVNq57Fx4B-ud42t"
    "skv7LK-bXvCvKhKXMZ3u28m3ljJp3AYCC8zz7drjSGlAMjvoa6ndQl6P-pYdbIPhj0dsmbo1pN1y8cxNNKltBaz1DCKH3fOKv_w",
    NULL,
};
const char *const tkfx_text_kid_unknown_bad_iss[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjBlMGUwZTBlIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9ldmlsLmV4YW1wbGUuY29tIiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.Q6W9Hu-vYkb"
    "q4L1EUpOy9u0YPYgWMHWsk2dzUm51YAENHlX6d4j8jHpTzwgzxuJzxpm--TaWB7hMUY6Ptvv8Ljr7grw1QSXk1OOZ0VexsLx6dlk"
    "SOuCCXdmC7z65ugi_Udv2yjYrRXeEocz9jyG6V3UDuPuJXMgVMJ77ZecQAcGqEyJlq8-YIhEa-pK6ZNFdC78jYrz6t4SHa9t_OTm"
    "C7vUl5a3tRcQAEG5xwmmBZp28iTRvnQcZU0_TsIou0AK_SCsBeARLxvFtPZbVix8fHwDFhOtlAsBogiA_gHZo5MH2dMVrmiqCzPv"
    "yDY_ZS20j9w6wKYiEMn6wec3tcCiSwQ",
    NULL,
};
const char *const tkfx_text_forged_attacker[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.ShNA"
    "DniZI_qJBDRTinU8L0Fnk89hpoB3U09XAiWibsKZ5tO0DL5qpAQEEeUdY5TiNH8JVn7pfUxzgMt-ruDCWSu8H4bRgAhdcqSp97jR"
    "bK4OCdz21Yu-fprdYuQMLGw5O_DP8i3GeueQR3pM_Mi4pF4jdvm_iUWgGdfH9DGPVvr5i1UfrR1NBYeMv0eSy-gecnhlZb7Al0NH"
    "GTmhSwEUFuAc5lxlsjchBvXOFEgYC22-7mlUHxDNCvCz0V0XkbiU0aNySqfuJJPsdqZIjIUNSgaPj39j048kDqbGaeKt3zbLyKgL"
    "DKEiYhZOZbYiTo8kArNIVIqnv3IN1_mRMHCJhA",
    NULL,
};
const char *const tkfx_text_forged_embedded_jwk[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIiwiandrIjp7Imt0eSI6IlJTQSIsImUiOiJBUUFCIiwi"
    "biI6InI4cTVsRTRxMmJqU1FrVnJFMTBFeW5VRzh5X09sYnEtdTU5MC1TYU5VSWd2V1F2TGljc2tQVnA1ZWd0akZuVjUyWkNYTXZF"
    "akRETmtjUF9uUUV4SV9wcjZGQ3kzc1lvdWo3Nk1VdWVEdC1zQTEtQjBVeVFBX3FRbHRlWVp1dlBMa2o1VXRTbUZ5SFZIX01oM3da"
    "WFlzc0FBakFtUEdKOHN2N1pfUmQ2Y0VlN0dBZ3BHZllPaXp1RUIydVZvY0pGb3FaWTZLdTlMME1RbHU1dUt5YWFZU0lhZ1JpRDly"
    "djlJR0JVUDc5TktwX01GYnZTRzlGeHNsUUlya0lZZ255eDJaZDA5WjV0azduaVBjOVVxWHQxNEQ0TkhndkVfM0JfaGF4ZE9YM1Vp"
    "cnhfZldUQXh6OUNka3JhdmQ5aFg4VFFKS0ZITXNBU0hwS3Q4T0RQWVpRVjRldyJ9fQ.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3O"
    "Dg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2N"
    "DgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlI"
    "n0.fFO-SJJ88SYBBeDJ7Doa-9cuHhktLtDDdXA9PxVGohbsXPd5N6b4QPz2B2K3urLHn2SZ66MAtQTEkcpHFQ4a08QBxg0mAbU2C"
    "n-fWGWaR-nVjJA6qyBb8vZRmKRRWuPxZL5iLFFUZeaQfITR5Z2NQhR1RF-nr4X2G1Q2H2ggKwluabrLXkp9Sf9Hbo2I-E_bnpbSP"
    "LGRkLS3OC8hTAifFtgOGSFqbMJrAPW6AqC-au-z4QThL5bI8doRQB-60N_06FBNtb5-N2YvbHZ8UdtWSyY9YgBibYnNsP5OyPFdX"
    "gxF9wgJuFr6qD2mpTmpPuYPfXEEb3u4amYA6aQBAo9cOA",
    NULL,
};
const char *const tkfx_text_payload_not_json[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.YW5hQGV4YW1wbGUub3Jn.sE8pH9_pd-C32tOscoK"
    "g1WW2KAIemHMInQMXpkoNeyacVD2NUwCjSiiFTn7MVcGgHO3Dz2HQMVddbvEsgAeVTKxH6p-BU-PtF-nRyZQ4v3xy3YCZnkeD1NT"
    "39yYHrselWv4aXcdiK9dWxseHrLqt6uzEvjxYT2ruEbFv-KwyFXoiLx0-aGTvtlWE3eoYXuW7r4Fq-mwwlG6D-OfTNqU-PXJ-JoG"
    "khH6TUUjWxC-gUexHOM54CfbHwkX3UT5B3LhK2Wj8jXkYmu5mOJoS1pBjH5fYTjSTAybG1StPdHHcE-6SPAYHmgh2KobVniqkzua"
    "KnqyVJcDhN2VQFt9r2eyKDg",
    NULL,
};
const char *const tkfx_text_payload_array[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.W3siYXVkIjpbIjBmMWUyZDNjNGI1YTY5Nzg4Nzk2"
    "YTViNGMzZDJlMWYwIl0sImVtYWlsIjoiYW5hQGV4YW1wbGUub3JnIiwiZXhwIjoxNzY0OTY1NDAwLCJpYXQiOjE3NjQ5NjQ4MDAs"
    "ImlzcyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9XQ.M"
    "dW7fY7zg0-3ao9nig250N038B_mx3mo6cwbs7UOiiE4PfTKa1W6VrythAjBycyAfya-jkPNpPoddStVM8rAEXkdm9Qpwfx_U7WtZ"
    "4k_3di_4GS4E0gI_wtKAJ3tn0KDn0fJvNjbxSRBUojvkAPu81LG9b-aJ7_gyvkqZrplWadaAnFhV7TKsQQNMB2onDR9P-8xUlPcp"
    "307MGPpcSM65mIHSBd3lPbRUTj5VhbZKbQdXgLU3eRG9D6ZwSisoep1SO3yKc0XOmaQPNz-SZRoIW_fGxQpRmOkpS7x4CbCNzAvi"
    "Q4L9kMs9u28vTmtLMf23-w-Bal1XI3gUIVCYO5FYw",
    NULL,
};
const char *const tkfx_text_payload_trailing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn17fQ.m"
    "e21HFkL1E05GGgTttW0_8_0P67UJ-_BnYyI8g1zACaNHUVqs4OknKxxdJ0QZ4352J7GpCU0c6o1C1YUFWUoQpVB6Qj9yEtt_-0VJ"
    "RaJl0P5MAjgk35FAgynHDcaA2LspLzA_08TTMZBj0YUOXwwrYpntQY2jZ_YejIiwEmThKeM4NaVgvXtZNqRN03y13r-nx7BULCyK"
    "_mXh34GCBcOC9AAJGwQFjYfz5Jl8W5awm0xDPNsdpgMjZEmWd4jDZyUIVBTz2ifIyAmwbhkFE4IVTp6bwqkpleHELe0eVwk4UjcO"
    "IWZxyYvbirj2sXXVLrWimjaXLZVWr_rD7n0Gjoz0A",
    NULL,
};
const char *const tkfx_text_payload_bad_b64[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0AA.bq"
    "yB_WsWDooy2uCVM_YeKpfcoM5L58QntIPk_uS1IDpJbSjDDl_Nz5ZoIA9I5iRV6wmqPacC6sZqOlsRZ_LZxvdrvaLfjMbgDeRtSN"
    "LUQj9EEMUXX8_b2wsr5-ROLbaSGXqGPNYy6gEqxfChyQ97vxxQMxk1g0d-uSfMdt0JKSXuqYoGHGpCszR9_PIyUBTL5prD28QR73"
    "Le09LaM_tAWTi6TBdBNCKiN7TyDwnff9e7FCL5rbd3-yn0w1H7n75lpPD4ltTe0pBwP7b11aR402EP98_w_MwA_UMh3Z1ak8Kx9M"
    "c6ojUk_qRzS2SL8boZEleOo41R5piB5HR-vrLsCQ",
    NULL,
};
const char *const tkfx_text_iss_missing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "bmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.jGg_x8CpGOD55mmxNWtxQvx_9OnfXrxzi4d6uL9006TzVlVl4MFRVjV"
    "loSN22p7Q21K_AfbF_jBVCIZiKZp5_wDN8iijH673bboMYDPvz5lHrnEhvxOb4NzWP6A98z8-iliey_ONJ1L8Hm4J2W20KcD6bQC"
    "CcC-Sz9XvzAzjmZlFKXZa6tP-f5h3XrRJByJuzEXsaVMUxro7zvcY4JTITJBfArrShUS8K4rKOvgiT7l0M4vzB5ETmNu4vZjZ5_z"
    "EpwXYqWMK_miCOi46OGp9thA0byNBFSrnF9rU3ZWkxX-kllAFUYVYbDuOMy6tsyYt3uMTADg9EqV6Xz6qDxl4LA",
    NULL,
};
const char *const tkfx_text_iss_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwiaXNz"
    "IjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQifQ.pJ9iKOLeWog16N4bqi2Dyrn6hBz-1iDqJJ0TPXs66RUlSnhnDdnTb"
    "uQsOuhZvE2M8BdO4sq7Jkjlz1PuSU8w9J-h6AZSIZJ0BnqWGQFAGWfYUyRFAnjEFlJTxYGFzTNJxxvb06y6Jrt2dkJJa03jA0OIV"
    "hAOJEwvElhJ31zgBRV7bHx5e2FDDfycQ5M_BJ75hE2YzNpYSH0ZqkT2ZZL40RSYPFiO6aMrpj4ORjrmcLRUWK-bAggQKtS3DYGNT"
    "fGqD4IFhZKltl5TYR9SDNIMSPURLv3g0__ezVQ0bsBU1YF3DITfgg1QvvTzLqQpvvEvbOib4ujGPzF_IXp7QcZgFw",
    NULL,
};
const char *const tkfx_text_iss_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoxLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.PTkbLoJVTqX6DR8d0DjqlCIA3LMYKQv8qh25GMBeP-e4"
    "r_EtrScoGD74R2nzPsixGpqD2iPXHOguyelES_7_aui7uwgFn24XNhU6RYv4lDkVdh7ej057VqED3L9asdzu_mXdWdmD1Y01hLlP"
    "N9jH-zz-O303oPp3XfzwzCnT40mE8KDnW4HwCOU786QMYlI7SLdeOuFKrsoKlgpkODLM0AFJ7ZC2I2M1LnuNtLQ7AXOSvjTgS9Ps"
    "hNb72orljbnEsCU7hbjEvoyoLdJbue1NZfd_-ZkJEc6yU61dVM5gJ9HyqE2OQ5oG7jk4C54z1b5yTrLyzVxZvJrF5aLPCUnkTg",
    NULL,
};
const char *const tkfx_text_iss_slash[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQvIiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.MP6"
    "vCVWlC70ALvWT0oWNEqMRzTBqnGV1_-qpC2cf-ro6EGMqHUAMKO-dEx9H7Cghm8Cz7m2hQvKZ70fEJUzHlo8hq5RRSHDTHVInPZK"
    "pCFO86IuDYWrxe3DY4QUHXN-K4ucnYVKegfzw_9JecQMfqltfoQFud5UR_89eeq9hrXG-tWGhO9HF4emDWWOeXd_HRtlK1w9iY3U"
    "yojR1jhcg8NeuAlvlZJKGKBD0eYAHKnfxCVj1jQYXarFJqpBnWsvHKght1sVnTv7Dm2RehUukws6jqsLvzbQNKmkVsYh0SLZd_da"
    "sjzxkeq5Qd5Y0nfR_dmYitXMaP3sghAQHRg4Ysg",
    NULL,
};
const char *const tkfx_text_iss_upper[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9DbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.bDef"
    "w8xB30wOHSWZ7BWYW7i13wvabX5mZ96D-TBLWkqb9oGY4hLNXXO1MH7x8VQ0Qx2SKCbkRqSiJsyDg2dEJ0lzhLaKqnFkjFXGOZEg"
    "TkiPV3VqvOkeB6_IZY7U-33j51pqEBD5SwOeEPlSCeqV79HwKxZStBNUDtQogcOjc_eJb7Pro9M3-zB8aULpleOULaJv7obofEGn"
    "RX1EqEEBnd4GE3qfpdTPbF39O6Uw4uUER3FoIkyZoDHDuD50DQFUf4jl23hwW1wK2PzY-yAYgbgnbYzrfai29-5UnydSbf4xd9hL"
    "-xczuYAmn9KSTGKRG-QEjiTm1E74u23NDc4SmQ",
    NULL,
};
const char *const tkfx_text_iss_suffix[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQuZXhhbXBsZS5vcmciLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZi"
    "MWQwYzJlIn0.frgh018n8R-K_v4uGMumQyDT6OntitrvvkAHG6ElWzRZbscCwRFo6uTEw7rpAw1xRas1JOYYLLZMVjtq0fa3Qqve"
    "Liz1xu9Ck70VGrzaObMYka3XADUm_6qc7DFPi8-lbdduz_gqJRBqXOiLQgcVzZ8HtX7sgPoqO6qMMIIWbsuIOgEW1mOJpEwerV5R"
    "753Vj3IBXj9-GWpeZSdcuqJASIiTDmydq5jFclLT3RTLoT6NJshQMbj4pwuiYh3ehPs1ykPa5bhY4AiO5v4M2pMstzJwxXa23KxT"
    "Q_t3rBYXSmxRfyjk0PAN1VYWF1pGn_zsABHlAXcFkH_W381At0-Bwg",
    NULL,
};
const char *const tkfx_text_iss_long[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9hYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh"
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh"
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh"
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYSIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBj"
    "MmUifQ.MWYH4SZEplyA3-zTRihkSePeh0iyis-wjuJDMjH1-rQn00ghPrnjCSOnBOwCHNAa_WoCM1fMQi4DbpV1kPTIu64A8Bgwh"
    "efixEPfAPDsmJ2y4_IjmvH73FFUkMQMzbNegiq5c_uOhSsIOA_mS8swZwVeMHzzbG6ggXKdMEOuzjgdU6a-j7hifKF_qiyakBZvw"
    "Uq7S95ANnYep3m5zp0FF7-c7_KCJuPBT5B5ciGajpFYLcBSsZIrpQL-5gDaBXi6Qp8mQkWfRdkglXDlZqOHrrO8wax621yXET0uj"
    "OdXqg6x7DTKaHyflG_g3wMbKHvqEG9NwjQ-9OoTC3DplTMxiw",
    NULL,
};
const char *const tkfx_text_aud_missing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJlbWFpbCI6ImFuYUBleGFtcGxlLm9yZyIsImV4"
    "cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAwLCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6"
    "MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.b1RS2K9afDexvEuU7vKWjP8bnUcv_8vDISu0ehfloQFvn4DuMQS5lt3JOorXF"
    "_iDvlBDYZhVi0PC2PsPbgQ7to20iNfMtfySpxOYeG6k7JBtsSuhLxhO7z_WIIif99YHV2U7PRwYgRCGcsxcOllZQxa6_AtK5mDDW"
    "Zl9WglS749I2Tq7JTd9rnrGdasYWxcNpTbKx64t8Wnqinmp1UUdboiK13aSgQDZYmpc-YYEDjdqEs3bT7GvKxaFaIgqOF9qVJFVe"
    "N80zQKFrnll7T1RAlReK5tx9tpuBVQt1paYFBFwrtteT8BE1jYoRLhN3WlqoYQ-E1daRUmjQX4LxMfCgg",
    NULL,
};
const char *const tkfx_text_aud_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwiYXVk"
    "IjoiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAifQ.Qj7t9SdPz5nCusC6JAipqWTvI_X0eWAaRpEmVtoNKdYTbnbxE"
    "Kxev8WuBYnvqP5SHy9_DMvAS-U4fr5eM4wfQwlPljh7qdelzUfiAQC-kTJRyEhbVsr7bnGF_cq9sk8Qpw5R3_sB3V7y9nTh9YqG9"
    "CBwvVa3ZmhSJwaKliOSNTKgIEgaM6ZcdLsTogZdQkU8yaaKtjYk84GCws0S7lg1EPZr25CxRLwrRAVl2ans5VfUjmLhAWP0pXEOG"
    "0ZuCkxINNWheL0DDnCxdYQ3aZiojdTyVaknkFu2Bm8L2V9daV9OpkkxN0ZEodQoB0QQCGpRFS1BjgOjXeD0I1u4q_j5aw",
    NULL,
};
const char *const tkfx_text_aud_other[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOiIwZjFlMmQzYzRiNWE2OTc4ODc5NmE1"
    "YjRjM2QyZTFmMSIsImVtYWlsIjoiYW5hQGV4YW1wbGUub3JnIiwiZXhwIjoxNzY0OTY1NDAwLCJpYXQiOjE3NjQ5NjQ4MDAsImlz"
    "cyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.EtxBBa5"
    "GfPNgiQXD-4PG0oNfhupnR81389XTmsZcI0uHd7ZWtGe1RAWQVbynYVy0dFXM57-r2nfTx0PJ_VrsyOLrxI_Kya2bV0tswg0_YXn"
    "RqWhANnvAVQRWToWEQwtqUCdGb0RdlaQvzTDCizKG2rxQoxZEOaQGN2jeBlEpr9z3AxildYW1eIDRJHRazm4OauxvO5kDZtlgT4t"
    "gb2V4uybwsJfr5StXVFY0Y3rXOpzrRWPr0kaDSzDcJcIqsG9kknfGphi_xXT-pbtToUG96zI8FGqHAMNrtGnIOycWKcawdOWGDc5"
    "0TSeFNlAv3PK771hC8DgbfJi6WTYfTHyy6Q",
    NULL,
};
const char *const tkfx_text_aud_prefix[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOiIwZjFlMmQzYzRiNWE2OTc4ODc5NmE1"
    "YjRjM2QyZTFmIiwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNz"
    "IjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.UzNE4D-K"
    "tSq3h2qons79BBBEjoG9hBAie5LQck4w5mfEqzauJWnPHZ7zZNHeReyfYCOy-Gjw_8PjHGHD-LeuQhiZBh0r4CJ44dvT0QNI7Dj8"
    "NMD0zEq6aC8P--TTcZpiZD3DZLc85qZzCH23SumWAOhcfAzmNh6PPGM6GNx0xrh5uSg8vkpDsqmM6dxOu1pm8UNbRs_cHrPyJx-5"
    "Mz-HNO_7B1CotUfBqIByFfCRbU0m9_FHoSbeNG74az8op9z39BXRnEswnsYQhgv4oaPFB409NctuNE07S5PehxxYzWliDz-6CteO"
    "v-wEg8X88QyPkuELjrkeo4KLx30S-zQqlw",
    NULL,
};
const char *const tkfx_text_aud_array_without[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsieCIsIjBmMWUyZDNjNGI1YTY5Nzg4"
    "Nzk2YTViNGMzZDJlMWYwICJdLCJlbWFpbCI6ImFuYUBleGFtcGxlLm9yZyIsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0"
    "ODAwLCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUi"
    "fQ.oboqvLEE1TibiGMCQE79oEtl908lSYCWccHuPdspEM5VxRlFlh_TiIQAZTUXeNOIhLOA-m3JF5z8p3Oy3qW83DC-AClkOXg2t"
    "r1Md1WKiW5bcDbafeGvkrTYTkXRfCvLQF-tIX4iFleZX9mGVsQWXKLT25hs9B7qeu__tCkpOXNeyY0YropE8ipSn1og1664GZ7vb"
    "W9GQ2iAPUZP3QeD1XWrqDy7uyo1jZGwsszL5T7PAs4zoywmDdVKW1YirzUTD8iMT0HQ9VhGYSdbu8hixZTP0nyFxmvM1DCr5flvg"
    "2O00-wCR5H9M1Qf6rRGM8fGEGMMz-XztZicqeFW3ypnDA",
    NULL,
};
const char *const tkfx_text_aud_empty_array[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOltdLCJlbWFpbCI6ImFuYUBleGFtcGxl"
    "Lm9yZyIsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAwLCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5l"
    "dCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.Y7FMj2SeorQJZyuvRqaF81ijuZlU2GTbQsidXPs6ej9SC3VJ4"
    "Tbj-GdCGzRPdlu4-eraL1ZfxXg_Fikp93sKZBUOJNHTkcxjJONUS2aYHWbR7nas9Wf3DCzg1dGfJdyrVhCrnPxFOSsiTo2Apxc03"
    "WMSHigiV3PuxijOBOilnH0TmcbljzjltEF5yWPavKEuoffDaEtxRBHJvi7trHRrwNxRDG2D_86n54SfxiJ4IOU-G5ZY-SkT_-gmz"
    "pkBMdXjnbwXNO86JJ7jQYFHGsZEcM4S3nB3Ui73W7iI7lhCvag-mNe87KEW5iT_q4I9xTRWTLOroJfJFtBN1bbz45lyUQ",
    NULL,
};
const char *const tkfx_text_aud_array_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiLDFdLCJlbWFpbCI6ImFuYUBleGFtcGxlLm9yZyIsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.V"
    "fhNmtP8bk4lrlBUFk-LN08nzJrxvDKuBhvuvw3uD1TWOgN3i8jYPCdCCL849BRu7ceuajgoEB7SQIPhhPcckuiGoMrL2uJsZSLef"
    "y_ziyGkgEhpByXakuhlO7u6QKelM1s8sh_oXuAMAZWOFhpLb-e7MO2pcDVN06ejjFnY7fGgRyKIghwKwDgOGDiu8x0RWsF3N4iSr"
    "g9oVnp1P_U06c16yybgVl9ui0-r_qIWPp4qsEZ_lqjaKlYhnl_I9080jKJRy4aoC1HnBWY9m4VaVz6uuOttqos9rjLLrbyy2j5v6"
    "gU1dK5WL5yf9hb8o4X3_JMnycJG9i9f4CEt7vcRYw",
    NULL,
};
const char *const tkfx_text_aud_nested[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOltbIjBmMWUyZDNjNGI1YTY5Nzg4Nzk2"
    "YTViNGMzZDJlMWYwIl1dLCJlbWFpbCI6ImFuYUBleGFtcGxlLm9yZyIsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.D"
    "2s1gxyZPH1YhsmrFfi401UD2ABL_zPops4GvsBU8ABz77FtpKaEz89hidBXkQdqA-bcWdynUgPAdpRFrPTr-SecrZXRO2YC_VPQd"
    "sH9t9_QJyqZYIEuMls-oQgaiCECjus0gvW7-RiN1Mv2CX9Sst29ae0lga-v-qQiupzEhYmLL6acpFX35BBx2UpYaGrH5n2BCSJYe"
    "vYLqihoVGFjG3szJSHrevNMhC48U-HT7Ymnt7J0-B5CDuQ94czjUwJvqNoU8NF-YtTmPJde8YqbM-PklXItThwRcsVfqeBmZbbph"
    "Nmf6hHDA4cn_8URA53ehVpKFhtEfQZ_NYeOweT1bA",
    NULL,
};
const char *const tkfx_text_aud_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOjEyMywiZW1haWwiOiJhbmFAZXhhbXBs"
    "ZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5u"
    "ZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.NQzbVqrBWoVu4kbIJEOWfTqzfFNHawiVpewLa60YoqbMOQ6Y"
    "YvrwlMGxiF_j3C8vakzPRNtOYCP-puMZ8fbo9eSHc_0qFdW33zr9UJ80kS_hpVxHSUQV1OX2ee3KM0CTTjvs3Gw-RB_oJDMRupTF"
    "AmFflSYK7DD6hj_Kzbq9parmQNtpFBHQCnYprhk0f9t4rRb6x_LIkT-W4k_immr7U34quSMeCn9aq0rB6MS5-o2Oo9UdGKwQq3kx"
    "aVAIfeWP0YyPMcNpjcSljuMIPeeLq8ScewgRheHlu60Jev1sYBBeLgRurkKqcrObraYnkg2ndL7ROAv1EsPXPiRbqR3rFg",
    NULL,
};
const char *const tkfx_text_aud_object[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOnsiYXVkIjoiMGYxZTJkM2M0YjVhNjk3"
    "ODg3OTZhNWI0YzNkMmUxZjAifSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2"
    "NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJl"
    "In0.WVSdtKZdZM-eM4rQnADiQD4btDArf4eHIr5Hxw8bEZyvpY9qyQteAaL21eCy8hLnTTPHyRgKSoGhEhjWiZyHwvtGX4LWIEG9"
    "0sH2zs_V9fh7w81dwEtV099UvDmJkEz8Z2NYdT98PWVcEtdW1xWC34WcLUySegGDPvG8MFG-4eSsbHJy1FbcQfvnJqyxvNGgaxMM"
    "DDomJq6t7UwAg5zflLqQ2yvHBpLaxlKVdDnedgGjK2IactGh0LilvLsLtPMIgyTdSMcTkPQflbbZ4cJ6HQ8ebuzGCB_E1HolRkNG"
    "tGHKh9kh675kmRYagMYiEZspP61RnpR11IUnYwUzMjnvIQ",
    NULL,
};
const char *const tkfx_text_exp_missing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJpYXQiOjE3NjQ5NjQ4MDAsImlzcyI6Imh0dHBzOi8vY2x1"
    "Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.dK2a9_VmFZiEjH7xawk4hyPOVs7"
    "skV2_gXbx0NLTMFQVEbnW0s7ODRcoW1EkLbM4MT81jHNrsUtW2PBw3aFFbuXEdw00OwbQ4ZZFAGJxyT6S4IsltNiEa18tjxX0GrY"
    "eHro6MhTyBHrgmDwRn-VFK9EBZdmiaNsVGM5cjaiYhwrHrtE6BaNmS9Q2d9eeK-AnlJYaB7r8RyFaxRuPMVf6Kl2XxnkEwwVPkfN"
    "NGbCsJIAG2QmwMEwxhuThRqpooNSqkqr5cTiUPGSHDCY8YWWVXBu7X_o0Ca5mhwUH56llhhJbr9mfurZQb8eEvdKD7QNZgZ5UfvX"
    "QYstQX0_fhRbkQw",
    NULL,
};
const char *const tkfx_text_exp_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwiZXhw"
    "IjoxNzY0OTY1NDAwfQ.DgcE492F2g9DAnpjBBiQLmqFjbW95YXOmYulEzmXdQ3siDOgrsVQVweKvKrGPHVDbBvwu2Nz3a9ahytd-"
    "5KjkGy47KYJUhdZmZZ408568r-N9Xvhwuspq2sK-A4D-qjV-m0h9QSNFj8o6HarZa_IiFWT8-gGMSaLGkpF56X-FT6VMCMbkXI4_"
    "bIEu3sJlUxmqeZBupYqrluKHF7JRhytARCau6YbooJyEkdCei7nV0BZdjnes5c5j9UvBpT_rLwwgg57dztJO55QefPlpt6Yk5Hza"
    "QNECn55OxUnAALu0ijRPauIzkI8GgQ_ep2eP-Qk_HA4-cT61CPuOggeAvwy1w",
    NULL,
};
const char *const tkfx_text_exp_string[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOiIxNzY0OTY1NDAwIiwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.k"
    "aPVzTfpVjhaQi9NaXkmlcGsmZVtqTYOvHOQyoOoQNnTkD04fCw06b5JlYZKPwria5o-kjGJWL__BXxRc-OtMHcSbdQLjRbmTWxk0"
    "1BohJfAX-0eEYh5T6ayvDrjyaH_rgIv3FcRS2GCxdM2ZFp4rmz-BVmtxNThNahHxuzS5T4ZtvEdlnJ7mBbn5-A2hD4F5c2cz4udP"
    "3IOkCMKGZ1b6fcSxuKnzuVhkXRBqCuHcNnKlWIVOdusNacIOItfEIZvRYF1zZyshvCfwBXfh0oPfTNq5jlQ48QCW9_3HgWeZSTBz"
    "tm8nnoBm_1ljGqTcrQxscnSHSSJswmxkAEYbAgLQw",
    NULL,
};
const char *const tkfx_text_exp_float[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjEuNzY0OTY1NGU5LCJpYXQiOjE3NjQ5NjQ4MDAs"
    "ImlzcyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.Ngn"
    "TcQWwIeYieVr7XyykM9zn3miSk0Ws-gS53CDiwYZBWDlARqiOtVXMR86uSKs8ZAbXCItX0MlL7q0_RRFSCCUYtgXPiEMF7W7mV5o"
    "RH16hoK-wrRpl8-Elw32t5IVXnQ2N6mWslOIt99nmMnh1XC55PMXWyoXK_fnMI5teoOSQMjuYGAZeGoRAKR2_GEYn1gmx5qCXbHe"
    "krk-iRxQWhwFTdgklD4C3lcOnSdgiO2cfy3IBYK8aeyoZPtq1lyVOPxxmJTF4fPVmaaG-7so0CKnM-aDJVoKOB9GA_27sSvOyGdo"
    "kLNHXplzEUh1BkcRU4gkVQtUjCuvOJ-TBZG1svg",
    NULL,
};
const char *const tkfx_text_exp_decimal[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAuMCwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.Y"
    "0C7WRKBJZd5uLGdUd4K_cTmg70YDFQf7r0f8cvj-4vZ0Ibes2pVCwh3Z7q8P01AX4HnyrahHWHcbJJZbeW_qLaSjpW9PAI_v9jek"
    "n-FChc6ysdpaRGuxssVLFJxNyIHMMkPCgguRVZuihn8PsZYNPrVN4nVM38m2n_ZRgXKZcfJm_AZ7wl2u-xgQlYZ5vPlbS-GfZUHQ"
    "QpiagGoGvJYY37zzj-iA9Y0rxxiTyaN49bK5vmEt6UuL26w9bOImnFINURDuA-A0GdPdhoWG5mas8U1GZTQmfX0JTc-1ouisrSag"
    "miSiCg6VPdCWEWiwc5NZBlBk_TKRlHgaQTcRqw4CQ",
    NULL,
};
const char *const tkfx_text_exp_too_big[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjkyMjMzNzIwMzY4NTQ3NzU4MDgsImlhdCI6MTc2"
    "NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQw"
    "YzJlIn0.cxPPFmhwAZdU_N3eU8K-KOC-nQNcAON3wqzeJRfuXenis7t8JaN2En6miGVr5JisRzX0DUHmybwcRooI8RG5kRrcb292"
    "a35sx_2g4z9fBD5mwbIO9kFvRL0946iPOsLA83wvuxdu2U-nBERPAhVmziG8l7qYgY9SnO4UMw4RBl3KGiwiqhNrZHj4I-PHkfE-"
    "74lfyRU3hGu5eMzS-ND8PusuvAcr-XeEqrRCZPEE69MNkrKuVGQTle2OqfLuZ8725Jc3ngDD5mGDRmg-dQoZ7EADA_A6UVaAuRku"
    "D0lDYIck25S_bMdi7FbtZXT3aBUnfHSZknPBlKm4btV0-EGITA",
    NULL,
};
const char *const tkfx_text_nbf_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwibmJm"
    "IjoxNzY0OTY0ODAwfQ.OlUBZ7eK2_UgO6n4a57rW18dtMK6vR5wwWvfR_-2FWGUZr0b-IjwivFaUKxt9xDZdggIgk7zUBhZHK4TS"
    "-8LgKjBFcyMTWpkDZTCqWpDlrutFro0SJ3unZxycMhthGhh1zoc9Hs8sm7GAEkZsW2puTLPMyJLN4TdzKjbRSxJQ2iCbhR4ORfbo"
    "Z5HjiYbPJorxwOPJd-y1zoG2cmf0BGyQFEqwPOkBoAM08JN-xVx6YC97Y_A2KQ4zgyYLJPjYiKudg_5UC8RiuHe6wCWVlaCMP_LB"
    "wHfPw5r2R1UX5QtT3otcQ6qC2FhutfawjzUJHkjGq9TGVJqhQnvphG61S6IEg",
    NULL,
};
const char *const tkfx_text_nbf_string[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOiIxNzY0OTY0ODAwIiwic3ViIjoiNmIxZDBjMmUifQ.I"
    "NRJVKZPUE1aQmsTGOgSMQiCTL5QWARAb1oMJXO2x4TsFBv2Is8WxmQmIYf8n98guDncTs9TyRHLjvfKzgA6H1ui7psPANMAXt48b"
    "RAbUlTioMTm3-YWprudyq1XsSPdfdrC1qqE4pbD8eJ5YXERnG4axNgzLxoPTyNbt7UpxS2sIyfmFS8GwzBfibQoXJIDsTZFDNBva"
    "e4Hv43m198vkhtqoKCtcpJpLJgQF9OfZMG5crKKBGV3kTYnEwAt37FbdHupRkTf4QTFscqtprek6M1Z-CCACQevrhBdV4lgblLDu"
    "w4DcfdEw6a7rR4yVAgk39z-J3WBTNuOVeFK7F35PQ",
    NULL,
};
const char *const tkfx_text_nbf_null[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOm51bGwsInN1YiI6IjZiMWQwYzJlIn0.hrMPHSZ6Bhw0"
    "BrFsUzbpfHiuHtAy31hahaaHiZVq6JRgQXXCXTz5OJTL7yo_yAsbG5dGfj4SurdkMZ_8U1g-bqExrsC7kqBcv5fljAJX6DFP5abx"
    "lErWHSh3Xugtrd50eX6Gp5OCTfd86DV9268_XiG9KSaYsmlbxqmtQtoUwlp-a4rdVeXh47C2coIhmC6gGN8QgXMFhM93sUxmFpnc"
    "3sesnM50ytK7Vo5mt23k2Cr7D-QjOaqdz-9uAMAEM6N_VeA1qtBsW94Q0kdGywSeBWm_BLwFXmAjCH9ROf7K7OHE8LPlkOxhF_3r"
    "wM1mXKRTZt6Ys7suV8mrgN1nFpqG9g",
    NULL,
};
const char *const tkfx_text_email_missing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZXhwIjoxNzY0OTY1NDAwLCJpYXQiOjE3NjQ5NjQ4MDAsImlzcyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4"
    "YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.npgkaFCOVxNW2oWAVrX0YUK4LOse7Pbu1qLD04y"
    "Re2JwLXI3iHANMuHgqMY3m30lyYRaT2s_GohFHg8Ax_x_4mleF3oppZ8OzV9u4FuRGhWLtIWBtsMCpv45_XU11tNjgSEiPjV3Fju"
    "fE6N9x1OImKkO_gmB0mh4F87CeYwqidHtub4XaI2EyK7peL5T1J_bTzS55R3MD_xK7JzDlbiWLu5Vc4Yq9CYYO6Ez6sgflCSnXIw"
    "PdKJAePEjiNYGOby2U65VPA5u0Oo-Ahbw9ckwzK_N2rLu4PZXKuBkRjSd22lrPn9l8gRtpQHn06Uemq_W0DNsO_Et5DjG1-Tvr4X"
    "lrw",
    NULL,
};
const char *const tkfx_text_email_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwiZW1h"
    "aWwiOiJib0BleGFtcGxlLm9yZyJ9.rPtmEww6V5xhcrXF2huppMIVMgdMBmSg8iQBqnm6W_lZ6Z3Cji7zxSSKS2goq-rgxJE20BR"
    "YQtIbnY7C0kW3rnYU-vllONZkw_bFIpV113EkWQqVVV38LxgQWJz1xbKnqtq16dCikoYdYpwv-oWGr78IDqZBENcY45FIUvHhLN7"
    "4dxWtE1CTdUS9DWrFtslgNhvXJoWkoI5o3flJb2Ui_f-CllVTsnoaoTxAwim0njpxp43gJOXzr3KbzbO9RIBE5hMMq6ilpqq-rr-"
    "CrKdoUdQyi7Sd5BTYpQlJGFn_q0Nm1YqRyWgcGZFXBO7nLxvnxs5SiXYDfsDeLjohS8FWeg",
    NULL,
};
const char *const tkfx_text_email_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOjcsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAwLCJpc3MiOiJodHRwczovL2Ns"
    "dWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.aPO7oyApWyRYHj5sfh0D4Cepf"
    "tK20jOdb-PikAwGHoLG45XIEQKuAMchAtg6GRfWCon7MLAfEruT6rGSofw4W2M0otZvRB4X4taqdkzS3Dw0L-_JJ1fmLMbmecWQk"
    "FtBVjh8NLsQqGNR4Idlcb9FUw8bJxUStMTce4R1ySqOCGsybzAm_Mo-kGehD99uf3E23I_JYLEX9xZ58ouMdAWGQ9FRMiFynJPO-"
    "CqNhiZ-ZJeEG6Ql_-1y2CGCKfgeP5-yxYIBwbUa1s-OmEHCdwGe26-yseUPJbqgH8yW0euKS3B35rwuecOPTqlTbH-NmJ862g-5P"
    "Zdp34JRe68UBsTt7g",
    NULL,
};
