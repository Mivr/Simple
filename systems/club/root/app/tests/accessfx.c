#include "systems/club/root/app/tests/accessfx.h"

const char fxa_issuer[] = "https://club-team.example.net";
const char fxa_issuer_host[] = "club-team.example.net";
const char fxa_audience[] = "0f1e2d3c4b5a69788796a5b4c3d2e1f0";
const char fxa_email[] = "ana@example.org";
const char fxa_kid[] = "5c1f0e7a";
const char fxa_kid_unknown[] = "9d22a6b1";

const char fxa_doc_one[] =
    "{\"keys\":[{\"kid\":\"5c1f0e7a\",\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"e\":\"AQAB\",\"n\":"
    "\"th2w8zWflihjYVgSc0iCSUh_ruvwLaSGmiCXVfTxckSsXjAtEMkSSIdPXtEWebI7x0BxJa0_b3Elqxh"
    "HIIaMZVChQF_L2M_NUmS2RRrimCYQZJSbqmi1Lptz4z8CzahlFjR3nSfXPyshabnLHnmMn44hN3vHH7H"
    "oz_Rl7ol41kYhV3EsfM52x-gX8QwygfgLwaoA4ki4J6ydERjRMbhreCTJy5TrHIaE_pBYRz7xgjuHJ2l"
    "MSkuPZzijvJNcXsWsPRGXSRF0xY7AlPIeDECNJklwjK25Gz1_xjFo8N1DGzACHz64ama3dX6LUS5qwny"
    "6x9pRy5oxbP_PtXAjoj0e8w\"},{\"kid\":\"invented-key-1\",\"kty\":\"RSA\",\"alg\":\"RS256\",\"use"
    "\":\"sig\",\"e\":\"AQAB\",\"n\":\"th2w8zWflihjYVgSc0iCSUh_ruvwLaSGmiCXVfTxckSsXjAtEMkSSIdP"
    "XtEWebI7x0BxJa0_b3ElqxhHIIaMZVChQF_L2M_NUmS2RRrimCYQZJSbqmi1Lptz4z8CzahlFjR3nSfX"
    "PyshabnLHnmMn44hN3vHH7Hoz_Rl7ol41kYhV3EsfM52x-gX8QwygfgLwaoA4ki4J6ydERjRMbhreCTJ"
    "y5TrHIaE_pBYRz7xgjuHJ2lMSkuPZzijvJNcXsWsPRGXSRF0xY7AlPIeDECNJklwjK25Gz1_xjFo8N1D"
    "GzACHz64ama3dX6LUS5qwny6x9pRy5oxbP_PtXAjoj0e8w\"}]}";

const char fxa_doc_two[] =
    "{\"keys\":[{\"kid\":\"5c1f0e7a\",\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"e\":\"AQAB\",\"n\":"
    "\"th2w8zWflihjYVgSc0iCSUh_ruvwLaSGmiCXVfTxckSsXjAtEMkSSIdPXtEWebI7x0BxJa0_b3Elqxh"
    "HIIaMZVChQF_L2M_NUmS2RRrimCYQZJSbqmi1Lptz4z8CzahlFjR3nSfXPyshabnLHnmMn44hN3vHH7H"
    "oz_Rl7ol41kYhV3EsfM52x-gX8QwygfgLwaoA4ki4J6ydERjRMbhreCTJy5TrHIaE_pBYRz7xgjuHJ2l"
    "MSkuPZzijvJNcXsWsPRGXSRF0xY7AlPIeDECNJklwjK25Gz1_xjFo8N1DGzACHz64ama3dX6LUS5qwny"
    "6x9pRy5oxbP_PtXAjoj0e8w\"},{\"kid\":\"9d22a6b1\",\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig"
    "\",\"e\":\"AQAB\",\"n\":\"q9srISUtsbjsot0kk9JoC5d77hcR1sawQEZADM1RHCsSCbOb1ej6_sQ3Y02XSH"
    "cjip1HG47OmuEFc0-IHF1HZzRJYZhCJEYSvNeBuD4ntNK6Jr7uImXGIVXLaJydfOnhMxgOy4T4_ty03-"
    "6PLLKikgQ3bIvauM6WcsYY6DT6HzU1ow30t6smzI9pws5zgKgDdWz9sJyflTLtfsJcCS2VGcnXRsRz6g"
    "anr4uigOmW-AaUep8QdUra6ogF7CFnHRJUacvQiG3wTrJaNPQV8ecRBYAQkBKliEc3mXXQgrVIoI5DoC"
    "sXsIvVEGKXVPtIWs-7fnsoVhF51VSGxSjOm1f9RR8EeN1jgrUQvA_SxWe4EG1mCguxUbwUg9u6AOgjD_"
    "3nbhGqGLqvzgVGJPrKtx4fOK77USPD-hT4PsppVGlUBhEM0YDWtD5Z9ZI1OprXElB-xR8qgSm0vQqqTM"
    "XlivDSYkW_3MdVCExFtWBsUFESXjpOG19lEM-UYGgGMF4gtqizpZMCozMgcLcRzfuBSTTa3ism8Ecjt_"
    "NK0qCjHWPk9G6SL7kljCfq_GP2VziyNxVjxq9EFKco_4cUGMhsB7E_dLMVnY7xBLWWZ156BcYlQlWaCs"
    "DgTOruKQ5ZL1_fnfdDgmt2Hsx1LTroOXClIvleP1TtS_3PpbIGuY17vwS9P88\"},{\"kid\":\"invented"
    "-key-1\",\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"e\":\"AQAB\",\"n\":\"th2w8zWflihjYVgSc0"
    "iCSUh_ruvwLaSGmiCXVfTxckSsXjAtEMkSSIdPXtEWebI7x0BxJa0_b3ElqxhHIIaMZVChQF_L2M_NUm"
    "S2RRrimCYQZJSbqmi1Lptz4z8CzahlFjR3nSfXPyshabnLHnmMn44hN3vHH7Hoz_Rl7ol41kYhV3EsfM"
    "52x-gX8QwygfgLwaoA4ki4J6ydERjRMbhreCTJy5TrHIaE_pBYRz7xgjuHJ2lMSkuPZzijvJNcXsWsPR"
    "GXSRF0xY7AlPIeDECNJklwjK25Gz1_xjFo8N1DGzACHz64ama3dX6LUS5qwny6x9pRy5oxbP_PtXAjoj"
    "0e8w\"}]}";

const char fxa_token_ok[] =
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJk"
    "M2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAi"
    "OjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBs"
    "ZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.NOSwBH8oVWdx4H3XtADN6Nif"
    "rMuxSLDBDgcYqV7S8p5n5QRrXltfGYbjTOpWNO-EhUGR24ajgfvim1Sa-CEftelNHraragCdmzTsDpR_"
    "mk50FRog8YwKHYTlFOXZwIQOkOeCtfwo--_leMbQV9B5uyuPnm6rtfnBoLVlVHwYck34xnauP6OKis_Q"
    "GT57o-hGEuxfh4XtVsHts3fBhmGqh5IY5pZ5xSU2w_DWs8vF0_MX8N3BO1seb4yMWx0SY_LYMOs0vwTA"
    "R7Kz6KzM9ZgK5Du00WX38IzMTZEgQ7S6UHqd1_F5svicHyC7WQ0rVElXf1YXjfJ_3_bC0WD8egRXwg";

const char fxa_token_unknown_kid[] =
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjlkMjJhNmIxIiwidHlwIjoiSldUIn0.eyJhdWQiOiIwZjFlMmQz"
    "YzRiNWE2OTc4ODc5NmE1YjRjM2QyZTFmMCIsImVtYWlsIjoiYW5hQGV4YW1wbGUub3JnIiwiZXhwIjox"
    "NzY0OTY1NDAwLCJpYXQiOjE3NjQ5NjQ4MDAsImlzcyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4YW1wbGUu"
    "bmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.EKPcRbVN6qXOzmBiP1nn1jmRX-Y"
    "cww8pDaWYS3tfCmb_zB2Mw6mK8eb15GWZ8J4vaShm4BC2SxoazKS57bmJGqtraJYBzaVBZ1_6jq_g_4L"
    "gS6j-FLbmuz5kday4YeyNpebbBl7qXtIGw3MmVNA2dlCdlbzbj9Y1J8ZDJ62-_8FmJPqDAIxayqtByIY"
    "A_K2Jz_4G2R_ePzfSHUNzhlhGFVm3_OMa2yVIxazkBUMtj_uz6fHYVRZ_CPThn3TnYTC9dcws52t18qk"
    "QHwms7ZGkGj9fftUT3EyGF7ayBg8sVfTcatsY7Kzi5L3YUGJ2Ia6aVeh-OYaHhILT9pNqq62VxSmGutt"
    "Qfgzaz11jDKycTVueemiFO4O0ZxyHBVnp7gvzBqN7Du8KyzjDgksFO9VNOXvicXWsz6be5eJKj8Iik53"
    "XSxhQjV1So2hudkmKTHpezBZuxlzVeVgOWXGT_YoSDhYO1ZcSQy2aLKwpD9e5JIgjNz3CztpWruKjpV3"
    "TbW_OIYEa5NhUlS0J_UV6JC-AgLivhlcGXR0t0TiNU98Bv9s3UZ11MXsgZUd4rYBqmcQBFNlZFsdmr-l"
    "M3d5Wo4Z4Ui5s15ykGtR-WIVIRpWiKZ29LSvdszMUsK2f87e-bLmx200TnXBvBVZl8LML0OsGeGULbAq"
    "gVOcCObTDP56vZh0";

const char fxa_token_forged[] =
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJk"
    "M2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAi"
    "OjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBs"
    "ZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.ShNADniZI_qJBDRTinU8L0Fn"
    "k89hpoB3U09XAiWibsKZ5tO0DL5qpAQEEeUdY5TiNH8JVn7pfUxzgMt-ruDCWSu8H4bRgAhdcqSp97jR"
    "bK4OCdz21Yu-fprdYuQMLGw5O_DP8i3GeueQR3pM_Mi4pF4jdvm_iUWgGdfH9DGPVvr5i1UfrR1NBYeM"
    "v0eSy-gecnhlZb7Al0NHGTmhSwEUFuAc5lxlsjchBvXOFEgYC22-7mlUHxDNCvCz0V0XkbiU0aNySqfu"
    "JJPsdqZIjIUNSgaPj39j048kDqbGaeKt3zbLyKgLDKEiYhZOZbYiTo8kArNIVIqnv3IN1_mRMHCJhA";

const char fxa_token_alg_none[] =
    "eyJhbGciOiJub25lIiwia2lkIjoiNWMxZjBlN2EiLCJ0eXAiOiJKV1QifQ.eyJhdWQiOlsiMGYxZTJkM"
    "2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiO"
    "jE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZ"
    "S5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.ZHjaShv7WQanygPsNjMPVtV9b"
    "cAM7yXyOMIXHyWDNjBF1HuzFAChW021PXBXgoKtT04993_zAN7FZ2ECmtGJRRlkueUYKPzRB8_QltX65"
    "pW8aiQrJ9Qr90ryZ29L5t2gqjionvV6OwkP-GYIzKesmXoW1HTYXaQqFA4kvJ-FDXnrgggUHESuJemXb"
    "n9D-_hIIp16MPkHeqWFA9XClEyV72TrbPRCHVv4_88J9VXo7NiVchFSlGSG5uEnpQsR1t-taY7GkR6GD"
    "qsLiC6qwQg6o4Uwa612n6KaEcLhkhLw4qMiE-mw-JJu4m_tY3cfUEUV3JUUv0PKGdtYmxVjOJGhuw";

const char fxa_token_no_email[] =
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJk"
    "M2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZXhwIjoxNzY0OTY1NDAwLCJpYXQiOjE3NjQ5NjQ4"
    "MDAsImlzcyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJz"
    "dWIiOiI2YjFkMGMyZSJ9.npgkaFCOVxNW2oWAVrX0YUK4LOse7Pbu1qLD04yRe2JwLXI3iHANMuHgqMY"
    "3m30lyYRaT2s_GohFHg8Ax_x_4mleF3oppZ8OzV9u4FuRGhWLtIWBtsMCpv45_XU11tNjgSEiPjV3Fju"
    "fE6N9x1OImKkO_gmB0mh4F87CeYwqidHtub4XaI2EyK7peL5T1J_bTzS55R3MD_xK7JzDlbiWLu5Vc4Y"
    "q9CYYO6Ez6sgflCSnXIwPdKJAePEjiNYGOby2U65VPA5u0Oo-Ahbw9ckwzK_N2rLu4PZXKuBkRjSd22l"
    "rPn9l8gRtpQHn06Uemq_W0DNsO_Et5DjG1-Tvr4Xlrw";
