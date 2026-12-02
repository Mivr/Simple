#include <stddef.h>

#include "lib/edge/tokencheck/tests/edgefx_tokens.h"

const char *const edgefx_text_alg_missing[] = {
    "eyJraWQiOiI1YzFmMGU3YSIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSw"
    "iZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9"
    "jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.Gtuj4lWAJQ6Yg4Ac0vVU_xk"
    "0XmIt5fNsLNk9VK7eceaWVKUN7VgcZkAxDpBVEKuEE9vjjQb5DpipEzO0-yAI8E5reYCxYtMOr5TnqZ_hwrmnaPSuF07LP-IammG"
    "5IY6cSR38RJ6-RjXncP3T8CaARaSiH0v4kQit_HQh4w-XMrr_mQWvx63Re1YwNzyuGKeOn-nYb3njyBr1fDNmJW2bd5JAxc8JhFB"
    "zJJv75DHsgDMgJOUP1parpWBDjxj6tTmwJmHzpTLWGkQ452HRzG2hL9LYFImUJ_eTLmWjQSsGNEXFegrDlV8dW8ZVtOMtvRjuVWn"
    "MrnbzjoS51HH3yCukqA",
    NULL,
};
const char *const edgefx_text_alg_number[] = {
    "eyJhbGciOjI1Niwia2lkIjoiNWMxZjBlN2EiLCJ0eXAiOiJKV1QifQ.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0Y"
    "zNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzI"
    "joiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.LPcenal-Z"
    "LG-E-IkVzkhOHGsEq44DaMiliiSNTDH26asFvnU0dhUeoK5YU4HaJIdgMtLSnMrksoyAvttlhKWuFrpAHX_QdA75fEaqiR2okoc2"
    "kZIHZXTwd4NCO24AeJvDGLkokz8SJ5Dj2x7sv6ntXTUeLQANAEk52BFN7NvzPsKvTW1a9nfBFsgWmDTpgKvyysvkccG1GYUwOqlL"
    "5vrtfKUivIjCQ0tZK_84Z6wf1xtxTVczLjGqM0n-nnABjwtfwnrg1EbsViJ1KzGkWX1DXK43EWxzbM70dHn2s-IpfpiDxSJYlc2f"
    "a7-GeT6ezij-tqsfS8dGbL_x9SkFLIkdQ",
    NULL,
};
const char *const edgefx_text_alg_array[] = {
    "eyJhbGciOlsiUlMyNTYiXSwia2lkIjoiNWMxZjBlN2EiLCJ0eXAiOiJKV1QifQ.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3O"
    "TZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwM"
    "CwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.G"
    "PGLT7XpGg4wmKGKkuqw1EEQhkVpyZVRX6PBNpe77plseQAT8IBhW8DGRuhqUmONiJO2xEwuG6CpWYUT528c1iYwKSCdULpAkPtI9"
    "uZDlylL3mu1O1KBwciCtPgec9puDjrP9ufFX9x87sWuKnOaWBarWXTa236CGClRL2QThEkvuyBEZp1aw_fHrqj268IFkMvL6kdYd"
    "56KW3pTFgJ-42Hrf9b6UtMYV1H9_iuFRW4s0ofhDsrIgv3NF5ekUUosaWgA9h_BAXLpGQImLcJ0g20LZO_nni1M6RJ5ZjD08tnY-"
    "Ok3cYf00bQZcIVy8os6ssXnz-DaH0e_NoHXO_-RcA",
    NULL,
};
const char *const edgefx_text_alg_null[] = {
    "eyJhbGciOm51bGwsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0"
    "YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNz"
    "IjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.fRMZ_j9C"
    "xJ1wswz1tPatKn4tNJOP-dHNViVzA90hhI7cCcU7AD827r_tiGJFXquXgh05YnuvFVNvrGRSOfcc0z4EQUoXo9_Fk3iAty90vg7A"
    "28L5cVqyDPe3P5hJZK--x60zxTE12Ld2I9g7UA4aqV061kjsupf-tzdvryX-OoY19k6Wu8zNyLLOmarnCy4snXnIZTExjzOqNmoN"
    "3-5RBMr5P_LK3qXVFF2fLKdafgRRdrpdbr5YXPzM7OVj8UTksoMobAMLStBa5ZCBQnKu2O6Nx63WM1Z-eMEmAxs1KjC37_M19s8R"
    "cYN1h7CyosNiNdW43Fq8eedih5t3hKxZgg",
    NULL,
};
const char *const edgefx_text_kid_missing[] = {
    "eyJhbGciOiJSUzI1NiIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1"
    "haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHV"
    "iLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.tkEtPB1GYvwWDQFStGV1A_D43pu"
    "9Mieyh3LQ58TyW1wsIYrwM6TWkxAt_AXShAdjOBBqJCiZuCDQQZXjWetNEnZl9Tg6DZh4tWeq2gd2_IGXDHDubzI6oWwrLLMs3Fj"
    "fsv5rgt_cyu5afhCTFMekgtp7MCXRvDYgj2GZq4mb24mKFdnYFJhkMgRv0ND9uZ_LrjyJhexTJdkLhkwTSsdiXJJLAT-chUv1YCq"
    "XpS7ROqS8u8LfHFu8BbGfKSytD8i0PgkNwSyrvczq8K1HjiGsmOxy2tHhSyQTw2UQjRdv6ivaDyQDtB-KKXRiYG308K2z_JcJ6Hu"
    "SYrA6sA4U9GSSzw",
    NULL,
};
const char *const edgefx_text_kid_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIiwia2lkIjoiNWMxZjBlN2EifQ.eyJhdWQiOlsiMGYxZ"
    "TJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsI"
    "mlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1Y"
    "iI6IjZiMWQwYzJlIn0.jRYs6n3fwM0HnGaXqX3C0frEjv9XOiGor7zmSKDOZIAW8bZAgRwj0my_86_GL6RLnAAnyxzOv1ZS5tpP-"
    "mIZPuCi7Qn46REHx83uKbj1dZAu4cotcAUJlo4DJxBu_93L4E6usfnmafnEXJyg6-Yxc20LbaR9kHaWmjV3nXkLwKKEXXjCrDxm3"
    "jMNEtMDNv77NsQawWChDf29GsN2CC-YrdoKYAWFYve0jy2MjcUKyQhYVfOEs1-SW4a2qS8fVOdSLQ2FRYihZMO3I4tlnr0z2HLTl"
    "bAz0k1xH5Ds6vgMVevqAoVStXV-6XRKl9qOQeYLyDhVmyqEDRCjnFCmJx0jNw",
    NULL,
};
const char *const edgefx_text_kid_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6NSwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUx"
    "ZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0"
    "cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.O3HhEYLVE-KLn8NH"
    "Crtmo8IpaapNUhQy50WzJglXOUkMZG83bqM8ZeDxOr1nnG6tkaSmGp28YEk5P_aU2V-38uvX66BKdUJsUBLn1XLHYc2H2mW63buF"
    "YmvjN31xN3W8b0jq5d34_BsVpVS9664rIzwrHuJ6Jwo8D0M3alA7scZ_jBGE-Voe6syMMYgil8w-jFwSlQGeOhtm5nbnzcl4vpdm"
    "ejbsBSDQmUBcajKKV0hYxXSM-y1imyBXRqgD0-MWx-Ba4xyNv4g-zTYA29RtB2f_nSuc8VEMpKSfT1QPhNIEK3WWramEaeGfWjFU"
    "805_SR04r7KGZFxEujKD8zQxVw",
    NULL,
};
const char *const edgefx_text_kid_empty[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IiIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmU"
    "xZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR"
    "0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.eHOV36KuckOV02v"
    "merVKSTLigSz26RHMXKQVo7VulOs66qfMEpocvLO3LqEiVv_c3FEClLe-kNVaQQy75F0iSJir9nerbNWrrEOJkouDHBOcp_RhIIb"
    "7U3OjrtgwTyLJsIb_Q_N7olRELb_wzwng81GC2uPzfC0lJ2SPvKZXzL3GIO2rhlaCJ1ufIIN2A-TjgFGv0g9JuOlqvj-6BCCRykm"
    "qap1Sx8uSQzkKUk42JYjGgtAlXC85MJUM2qxlXCZyebcn89HK8iG2-o3UHBE4I92na_K-mUM-Rnso23NL9_BfkmNxK91usLhfown"
    "GxhOO1qX_PZQ5PxNGRk03HIMnKg",
    NULL,
};
const char *const edgefx_text_kid_space[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYgMGU3YSIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZ"
    "hNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCw"
    "iaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.vrG"
    "_Ct8s8CPpCzDWcXisfc8RVNheHc89iQ9ZHDtmHF07NWD_yOIBQUjjQ_XZkTrOXnD4l4bK-lUJKgDw0CqNvNe2wxG-RiyKDZBBEcC"
    "pTtGQTq3prc7T8_jJJg7Ov_DWs68PePqDg_nvkDSOTULkHDDgg26UN30-eprG3uI9S94vN1VWTlJK6ldYK0WpQh0jeXRxaPfDvZy"
    "K7tqsnsknAVTfsTsQtiqyfLB4rw2vvlny7waFV_dQHIsN1vzkI4ejhvfwh3rnlshHGH2ieYpwZxLa__eYkpUMYsglg1GhuHmI-Ph"
    "c0e6o6NeyWoybWckUqGrfKgHdgpT_jK-FGQwVvA",
    NULL,
};
const char *const edgefx_text_kid_129[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6ImsweHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4"
    "eHh4eHh4eC1-ISNrMHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHgtfiEj"
    "eCIsInR5cCI6IkpXVCJ9.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXh"
    "hbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXB"
    "sZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.AjruFXi1inXnQCCS2T-rNRTQ969qvb3hcpmzkKEA-3_"
    "jnRME34f9_3jIhrGWI7iATvI9C01GWIZGsC62Q4dmSJ-jJn7tYHMtK01vKrF2elg8Ntxmbk5sTGjdk2MfncKIGfeOD1CvDWt8hQO"
    "9UEOB63MJ2KTjMpsdZVVQ2_EzEpXpNPyh_DtPZodQjQssS65vq2zik_Q4mme0Z0VjfkyywcfXXSkHVu-GGzdAM_hKhCTe6rZE5j8"
    "qVd-WRgFb6UwDIZLEbt4OGpWkPfkCfnoOf8RNBOPuC1mGh94m8BqGdOw4IEk_aOQvKLv5NMoxiisKp5wvDPqVyzcrASV_4TUFFw",
    NULL,
};
const char *const edgefx_text_kid_unknown_bad_iss[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjBlMGUwZTBlIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9ldmlsLmV4YW1wbGUuY29tIiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.dhDnt__pFJG"
    "Yc3rOKsFu-yFN7a3MXNnfczTfgfbtF1jbb3hjCsTf0J86E0N9urWL4LsP71o9eOKKK_EBoBd4tqvfuo-3XJz2z7If7Gphe5LxxyH"
    "YtHP-TbPwE63t79E9RcN425Xwwt8wIfSHjcmH9N7tNyUbdomLsR-l_BbktJfcNV74q46gu2sClwA-ZP34ktKr2UfTFobnH_mkDtx"
    "WaHnkuRy-HqvLsp92idXE1_QIUeS9t0umdYA84IShWOu5qNP-DVOLUXiVyqMC5KR-fiMxv1BcKSwH19kQQ0mzVEqjCtZpZa41hxT"
    "k9AcAKJEINA90YDiCC2LLXKINqVkbSA",
    NULL,
};
const char *const edgefx_text_forged_attacker[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.aCQc"
    "8MuHkCv2wn245d22KZfyFYAjOAW2Z30gU6qv9TZxjGgIaRddppE7wDT7A5gFHjw6bMM3ih5XER_1ld_FOdzW0KmNZqs13yh2LxZN"
    "OA2X8yfC_wnL1kBUnvENd8W-AbXggb7l9f-rPQ__aHbATkhCP0SStWAnrgkjc2oY1y5bLJDsy_VPLeUZA15ebtM1RjX7es2105si"
    "Sf-36QiOC29xd_uTyKVQ5ioBkYcD1kxH57qHp2jIVM4S5n5CmoDMDNCkEtfFzcXL8inljefLkCoUHuMZJN5XNatAKs2xGxv-_UnS"
    "zgeTlc0EItiTSv-6MhVDJK4XyYY7NbcfHqx-vw",
    NULL,
};
const char *const edgefx_text_forged_embedded_jwk[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIiwiandrIjp7Imt0eSI6IlJTQSIsImUiOiJBUUFCIiwi"
    "biI6ImxUZWozb3JJTHJudzNyMkEzOUhLZUtLZkF1QXlHUldKekZKWHJBbmltUHl0U1FqNXNWY21KcHdIYTRyT3V4NTRZUHdQMFNC"
    "NTk2cV9tb1JheVJUeGRhSVJZNi1KZEdoZzd3d0hUVzlvRjk5T3lTTGJ6YTVZVFd3Q2hvT2lkeXlRa3paLXJFX3JFWFFwRDVVWTRQ"
    "Y3RWVmRnWk9rVnl3SFJXTF81OWN6cmRHS3B0cVk4SjdPZlI5YUp3c1dmUWN1UW4tZFVKdE1MMXYzeEt0OXpLVGhVLW9HTVAyRHY2"
    "TkZYalZYRktLTEswWml3MXBQS0JFc3BZMFBkTFJjRWNnVXd3WGN6NVJjNkFBRnVURGhYQkxxYWdzc1dFc0tZRWdjQmM3VlJwVVk3"
    "cHdiY1JzSWtGWVFnTm5kZ2J1TUp4SFVZZVZPMHJndUh3amdOd2xhX3ZmSVh2dyJ9fQ.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3O"
    "Dg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2N"
    "DgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlI"
    "n0.Afycl4PTSF9tPuSYeH7PPbHua0sXbKVzkyZX39i5hfTOSd2UDwSmFKx8fDhPSBfZes6KDm3ripgx4UiHIbquWonTBZlmIqNSX"
    "OZPy41Zex9Lj-fdqsFnhdn1z91NJTzL7uWm3VE4cawl-EVFOOCVcpH9G8yu78DnXRBPQWy3WqH2Hz-yN0MuSKhfF2P8KJhMnL3U5"
    "HA5bp8yCyXWXupG0mq_LnfWp3zHrdIFCUfo0n5W1M8DCUTAYfNg9Q9bXy-GBCzuxdarSkiwlGR4A-8nBwJdtSHgiq5xwZ1UVshUI"
    "YPz6Pif_ROdkb4a4iI_p9nhbZHJdC9TdNW78Yxb6Wkq_A",
    NULL,
};
const char *const edgefx_text_payload_not_json[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.YW5hQGV4YW1wbGUub3Jn.fxX_wTWiHvOwgHl-M_d"
    "BCVXSwfH9acx7u1u05xCiEwhnf9Wt-z8K9cV68s5cwsLpqHO3ZoBN0AhOjXKRkdnIEwxjsnjTruyDuckpvgC0wxzifLL42QLD-WV"
    "0kuGSr3-kwXpbNN6HnLg803VCoPzctXQ9_czWjy-ItCOGRbExwe0QkYO7RzodvRcvAInhAl0mYVClC4pQBsGYW1LO5-nmlq5MdUP"
    "JGwTd8wx5NjncpsFGi12v2_KB11M80hJBr5qouX90Wioosj7TMrjXxcpufbGndUpa2Q7UcKz0WflyLAu0bKx_0iIS9sMYs2RvBr5"
    "uJ7ufx2Wv3N4O92XUPGbiTQ",
    NULL,
};
const char *const edgefx_text_payload_array[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.W3siYXVkIjpbIjBmMWUyZDNjNGI1YTY5Nzg4Nzk2"
    "YTViNGMzZDJlMWYwIl0sImVtYWlsIjoiYW5hQGV4YW1wbGUub3JnIiwiZXhwIjoxNzY0OTY1NDAwLCJpYXQiOjE3NjQ5NjQ4MDAs"
    "ImlzcyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9XQ.I"
    "Tlru7NQkFa7zqu5FWW6Nh5oHch-HJ6AFGWsS1gMc5p_UJI4EaIQM7mnqv7W60lNTTbVWrNM94io6HOHMJNHuQIGlGxerFubiSRWK"
    "ZIEsAipwHRn5ZS-IYyylzSe_MQ-6MH4eOnDjxVuy-KA9R88Ssq9WI0JoLn7DYdFy5Jx_somJOqHniKQWgx3XBcTh7afY29RhHKHT"
    "eCpaX1ApBXwq0TbigJe_EiSZHc223Bqi2OTFNsY8gRirztxDTTc7nwu0O8LnS08Mti5_Y8ahQxLsyfB9b6J00seCc2EqBDHiG8pB"
    "UnGcP0bsUiDAtDN3uJWcEsnZiWj2QDUDJoQVeXjPw",
    NULL,
};
const char *const edgefx_text_payload_trailing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn17fQ.D"
    "nmfbOKxKcWaXZV5CDwiBO0RGMI2HCS0sdLSfvS5eQGahe5gXNZiiyqbKoIVuL2la9gJ4hON4qYrwOiMV_X5xsrJRQ6S5LXiTZP6Z"
    "X589lQ5BrfYrFy1DY9AvJ4YaghYYG4_AeUHMnlyxu6Hh7bDbWg0Ku5xPA6pdu93zoZ5XMlExsVCf0SOBmegrXgwC_Zw9dI2Bf6LH"
    "lUmbdv84XRukGOphF4g7XJZFys2yiUkzsow1AdyaxraHfuiE2RrWjyanD37Lvs6uqARaG2l8KmzMFb7uaJGA0KNkm1sHyotaA7cT"
    "475er73uQBlCE_eiL2dA9wJMmFo_LXOGU3FqotN2A",
    NULL,
};
const char *const edgefx_text_payload_bad_b64[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0AA.qv"
    "57pu1ACkoD_kIJ93PQVB0BOLwnRvJtorjUsy9twVMbdNF9IGcChDzGKwIylLU5aaeZ48ATXGCAa94WbUjPtS-rcBrUoBUv3sf-Qu"
    "9lCEbfrGptGeWj4AlGDUsAengm55X8nhHxeKhNWO5OBHai2pkwTmORu2vBlS4iu2xz_S1sJHl5bCrYktHRhgxhsyA0SvhgSyMpIi"
    "LUcwgzj4TL8tP3aB-QS_5X3yxJgOjlyr5XJOVREUfrX3_KM5JpZlOnnoCYcGboifxoxb0D67SAUHMcLm2x9OP26MksRqQpWU_22W"
    "Buo2D3BnWr3sVCysMWu49mTEfQEmOyoe5arZguZQ",
    NULL,
};
const char *const edgefx_text_iss_missing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "bmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.aZ7ZIc9mU2GQxBngEcNgS01OLpuYeME7YynigdS3fkJTJmgQgPqNrgF"
    "py5SFJPOTtR2Pph44LpkAHkXRl22Xsbg_l8HZzC2mEBbXNvS1YUGIoeH35zQk2GHyxMaeLCERPktWACTdDZiYUxvIymFBL8vTnH3"
    "5znoQQUwPWrW50g_mMfRzVsx15uDfYV4TCGhE2TR0OvumLPw9xmyFDJMdFpQ3IGQfYtBsbifm_5fuFTxVC-BFHk5z951n79lQM_p"
    "QE-uqcrjjkKbPBdheHawwO7hKn6lS_OjFBL_Po8SR_-Zwc44V-s5VPIzDMpIYwdy23ydX-mS05Xsw2exUqg3dTA",
    NULL,
};
const char *const edgefx_text_iss_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwiaXNz"
    "IjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQifQ.O07b8BuVv7i3EkJQjColZ1qlHryS0FS44SOBF7ORd1v6RKE3dR1TH"
    "ythJ8XboIRUc01lb5FTTBHblXk3oJy0pJPc2NDNfiVDB3iZoBBqjfi5RyACcFgpH0GlcScA8dzucmKnaOshniceIt_lOoPHvuI1e"
    "EdvXrIOrC4zyV3ljMVz1YBLIsWzqwkjxQ7aXE8JWHGSUCYeiOeYzaIOwiFeKzr6eZUHGoswVNPaKwlSKoA_bH8_Z9gbMJ9yFO4nw"
    "cXmAdd28CjIVtd6z-HzCmZ-tayiXctDZQvEQX6Wt6a8KkJKqcgEWddjWNrgeWBUwvkVfRAH9sJhp8y-m_JzHNWIiQ",
    NULL,
};
const char *const edgefx_text_iss_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoxLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.Hshm3bLWaCBI_oQEcNiwo5XHpOptKcfwZZlpBDEtK4gl"
    "OFbHQb2QDPjrUovSUg_56lew-PvzF5SHhmmNuzJqcZoQZztX7A-LOIp3eGPFvxCnwIUgdR8ZcHNnke5YacApJPxVscro2m4ryJkw"
    "JqK_xMFqMLg2QBC1mFYb19wXgZxEL9S7WOZuUrWsBxzS7kO6iooDOFUJ3e0ZG_M0aK4ylZYG-75rCgLW8AY6fzxKHWFGtIfl5_Yi"
    "JqpmVqwycP98NrNoht1q0Zy4-tPjIQuNyy9AaCsUMJchO9kP3l6yTyaQjYKFE33X4DZvn0m6ZhnhHYK_ygo-T43QGqQAxipccQ",
    NULL,
};
const char *const edgefx_text_iss_slash[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQvIiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.ocP"
    "-tS-mfRD0llijwzgkrxG4leh_Ne6YBWxa7dxyBEbUR24sW1AHJ2VrqLiZ9rjMbkRHYFNH91LePHkh5Fde5DmQDwWaJMwqzeC0_zn"
    "f9970QwSJ-pXeiIvvfjrfPvnZaDKkm2LPPWYq7ETk6rAYqRuDwTNWyIhbv4pczsc3uwGgO8qEoy2dAEnR5R87SB6m8Eb-CfrUB0o"
    "PNptGKCojLd_XDQbeCEYNpGZrz1inT_uJelodzXyym3Dr_ZO18Dn6aT3d4xA8F_vM_sZR5-cRhCuMpx8tgPWUqws_YKmjkIyL5s5"
    "8SypQwcwGcxOqLxI7zo8F4Rc--_zaghXBatpesw",
    NULL,
};
const char *const edgefx_text_iss_upper[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9DbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.HbRH"
    "oNxZgkEweGHHvJoQodfRfiIEXjEHjiVwPQveWc7-sNxjiaCGHfvmQ4hC1e-3aLuCvykvBCvNDEXS-rHrgwj7AIAfNrYvTQg5RO4g"
    "1G3_jtUzPHXTEbr8ibLqVTWVXNyqog2cpAMFlNotqipxIYg4pi6472ZRlecb-GKd5HA17VnEF4vERuhKTTMmzQ9enVcqjTyiMpfm"
    "ZCsvRF9mtaFvR1y2D8YMM8gvC-r07uqr-fKPcBQWniX6tkheTCFn4VUd0njrljlSCQx0m7QcJ4nw7lVUIej3y9tDtggf0lZ2mo5h"
    "YDsbkkt2zIPXt3k2p_jFiykLkhxRzZ0hcTk8Fw",
    NULL,
};
const char *const edgefx_text_iss_suffix[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQuZXhhbXBsZS5vcmciLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZi"
    "MWQwYzJlIn0.oxM2113SrIO5RK5fnz7zYJVa_ZTJ3CySCbyOaaDG_H557kmtTcowmvlY6D5MFX6rEIMY9Oj8IrpTtwRBxIpEwhJ2"
    "fPa6hUL4N8cyFxPBXittGrO81PJiJ4TdIXI7_YkdAOaLHQiHFlMFAKS_4bl3ejJ3CT8R6h-MbSnMcfl7n1X2ZYJioJAnOzSx6fut"
    "WnmCRXxejUFvVyHlujE2QK2qdCDj3C6oNPs_pM4K_E5lWHz8dO4g5PfN00FW17CdoWDVkPxyB-LYMhcQXaKFT7_xsqBXnlYgrAEf"
    "S_PNZAv3l9uquscRdb-h6AXmnniWg_m2wVkwBbfmOTwkb9TpoHPbRQ",
    NULL,
};
const char *const edgefx_text_iss_long[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9hYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh"
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh"
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh"
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYSIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBj"
    "MmUifQ.LVtTrOzGBFxcnhIsQE9zY7R1OPX1G4rgqMlTGiBPnbEXrLSHVzrZjO6FkLeycva1lPJF8vCmMPCbuYytxTE9_uy9gn2oc"
    "eP7f2di4SI6m_XZcqS_xgzPuZT4jLmGvQDSQxjDDAa2kaMIYDMiTn9VEUF-ng-4w0AVB7JeTrpmftC_AILKlMZW9M7LOVlFDVxnm"
    "sAUHpjwkeszl4CjcsQ38oqCzI9xXddHGEBNNUgcK96aZcqFswaS9Vt2zqOIFWwHUrbUKzS0tVveYNZdeI_EWpcbDeb7Cbb9MH8mS"
    "yqfTgIE3NOotywNPUMTHl4A177BAV_kPdC_TPeHVREL8s1HGQ",
    NULL,
};
const char *const edgefx_text_aud_missing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJlbWFpbCI6ImFuYUBleGFtcGxlLm9yZyIsImV4"
    "cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAwLCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6"
    "MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.gSSL36ukVqFa1QIiKGirZJlfvqwlG71XJs0oGoyhyAorovkePUgi83j3h7x0v"
    "J7WPHz8BZfWjIzp1qu54VOq0LzpbLet0lFe0YiwpuNJRBqnH_cvSw_bRjXln9PzoAh6__w0KRwcrt_DW9S9N9LshtvXWmy1fDE7x"
    "lCrqMnLVWTuLhYZSzSQP9KqtViAuLpqkYIHtYIC6I-2cFXSYcj2tGCcMC94GLpUmO57LxtD-4jkk9j176FWd9t5pjlW28BSXI9vk"
    "AJWllbC_CQdBNT3AQnhLwJ7cgfz8kgComL8zcsdy18sv0IXPRSOmiER-h0nwlEx3UOyL5nGXA7xuoM47A",
    NULL,
};
const char *const edgefx_text_aud_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwiYXVk"
    "IjoiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAifQ.Ye_RyoCPIUM_kF7gsiQU8fCn-QO4Qaclc1-y2AHAY6gx00Wgm"
    "4njbWowomitpPABMY7LKOcVUbnzSnSdCt4w3hiD1b3QWvSWxzVxg5nOJ14yElMqa0iG3cNOpmTtxI35BhwLB-moWP0Fh-iRoNZ2M"
    "JFq6S64I0nDeUlVFIqFf2C39_wH1fGZhRx84qUllmR-MWngJ1cNrahQNkZyOg8zxfEW5HjIYCV-PPicfwqFy-Bmt8_ZvmDTlh042"
    "zipp9PPpxKQQr8BnJnBf1mIVheqD7FiWl6XyBeahzGS-0rztPR4Bxaa27wCUgb8P3BJCrjvU114HD-zlyITaGKxDWip4Q",
    NULL,
};
const char *const edgefx_text_aud_other[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOiIwZjFlMmQzYzRiNWE2OTc4ODc5NmE1"
    "YjRjM2QyZTFmMSIsImVtYWlsIjoiYW5hQGV4YW1wbGUub3JnIiwiZXhwIjoxNzY0OTY1NDAwLCJpYXQiOjE3NjQ5NjQ4MDAsImlz"
    "cyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.tdOE9n5"
    "L6Ggp4dA4__k-uz9adIkf3WZbLrs1SykH9l3gCQ8007cOSIZ6k_5J6w2HowsUOl-hLkGYvLX_TnkDHJifLoVOTIdQky9l3DSr7Vi"
    "tVcRIFnfb41ZEondNKbLxJg0Er19SnZ86qTuEVhx8YaDF5fBOjXzEQWWbkN8GTn85KnjwbcZ8SPYIyxYJ9nbQVGI__e_SJp9g0zn"
    "WsoAiWdnaBPCqFwSSgfPIsvdxMTFyb4dGRew22GWYS3A-U0imQddoDxTBsmKC_flteI_vvvzUCyMZkpBNmboEp3tJSDy36cQKcLn"
    "P77fpBhSf8EGsJ9sxbUe4f6cSUl0gJCDqXg",
    NULL,
};
const char *const edgefx_text_aud_prefix[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOiIwZjFlMmQzYzRiNWE2OTc4ODc5NmE1"
    "YjRjM2QyZTFmIiwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNz"
    "IjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.A6zZzHOf"
    "FpY26SrVQCjCB8zRU4sloMabmLdt9gChL4yFVShMmDW9oeO3qgn6lvuK0y1zj7xUBIU5jHv3tv2ICJNq7q9V69ijzgUlBoiDdXFx"
    "xN7HnuRwMclEHRMbGXiweH0eYbr1mvFidQ2B5o0GcaAuBYs28L7XZWrOozUOvx0zp2CsHLVMuhQKz9JdZv4QSucuEU4uQ6AOjs0e"
    "KO97HNjcoXJoP70h4YhyVNfhVdXWSuX_Qea2meowC0N-hTwF0H5vWbDD3aer6I7krv_C-jQfnSam0XpPpKrkEzGRP1zKYvwqPo20"
    "Lss0jbnV_XzvekHlCsFoAIBTGnL0pW1MCQ",
    NULL,
};
const char *const edgefx_text_aud_array_without[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsieCIsIjBmMWUyZDNjNGI1YTY5Nzg4"
    "Nzk2YTViNGMzZDJlMWYwICJdLCJlbWFpbCI6ImFuYUBleGFtcGxlLm9yZyIsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0"
    "ODAwLCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUi"
    "fQ.JUhoQEKKxuz0NdbO0LhJ5bSCV8_TCxwg5zHU1L7cMWRhx_Roc3fuvNeG5oqZVrugDT9seV6jCtgooKfrpC3oaT9taiUTnk-GH"
    "r9Mv7ErIrINjBOmyY5VvFNWdrIF3f4Y1qsatZiny6_yQAMz1VJgP1No8rSS9HG5-FEs8-g4Ng0g3Ztcu9v1spsjxemsj4l4GG5Kr"
    "mu2s8ybqTWhKoVd81WWAVqX6UIFRfARYrX3ZvGhUwodgStZNSIRM3NRpn9w8vs9VFRXaEMuwtxoaFrOefdj2UCu6ruOGo74Vg0Ou"
    "2uYH4oZRGJ5d2ykiKObMH17fd3jrs-7n8i0MxwpOClslw",
    NULL,
};
const char *const edgefx_text_aud_empty_array[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOltdLCJlbWFpbCI6ImFuYUBleGFtcGxl"
    "Lm9yZyIsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAwLCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5l"
    "dCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.S8z-5RKADV4WxUuPMa6RDfvDz4ZS7QadJfFUGCdYwaHDg0XMU"
    "_c6PZvV-PXC053RNSXVjDXYHg6m8gsT2WWEYp5kS9A1G7x-lRgE0l3FFbJbtELtl3OKsRxRqK1bBZLdBmezZkAjXaS_6NxU0NTjJ"
    "tr7kFnWR2LINNTTj0ZDnw_OVNlMiZCQgfrhh0x7L7SGhAsSK7RLEXrE_YcL8_c2tLjatPKHETzflwT6nEUb-4P8hQSGo0dDQy2Fm"
    "Ca5JqIUC1TAIISnff1TGBtl5nBZQiuAYOkguzQdOUAUKrpaEX55fM3D0VkNIwss8p8mZxhNT8vnBsDH5LkfV2kBaShkeQ",
    NULL,
};
const char *const edgefx_text_aud_array_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiLDFdLCJlbWFpbCI6ImFuYUBleGFtcGxlLm9yZyIsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.m"
    "N7ejrGCFjQbcCjNc5ioZW-iDsMPu7B91sSr59BZXnwBXmvWoiycs_ZMeiRlSiznSyCvadhZTljB4BFkuR8lbB6WjceIRkN32B2zl"
    "2gBtJA_RuphaC6OSj21pwF8B7nITGCGqMBBtZjy-eVy9LO92vTVaaBu-81TF3mDaFOvMGHgH50qvHDyGCzgKPKvWfzydqi4VWNum"
    "4tqD-Om38s94gF5n712Os4qH-VTAxqsTl68ytoZAHiINgtRjYSFRPZl_821LueUQP2-5i10bS_pcCi2QUbZeMY7HiRpaSFPuRMZN"
    "IIVpT9QJWDOlfGBVGs3kAaZo1PBFqkOjaw5gDy5TQ",
    NULL,
};
const char *const edgefx_text_aud_nested[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOltbIjBmMWUyZDNjNGI1YTY5Nzg4Nzk2"
    "YTViNGMzZDJlMWYwIl1dLCJlbWFpbCI6ImFuYUBleGFtcGxlLm9yZyIsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.r"
    "wnikDj5qStpxCl4UYGX7YCPmErnONEcJhF9Tj2FQECpe_8sykOLuH46MkoQrttXuvBASRuF-KU_N_0h0r94XwdA9W2Ki2XomrN33"
    "hJgN-VhbOHrSUDIq_CgVLH4W1UB8iMLJzX5Q-dh0GiAjKZu-pNOe2kW6rmsT2gtdtJHff-AeApWRw5XZO2Vw7wNkC0XMG2r5kmiH"
    "ynH1cp12Ca8aP_U33TM8Po0JIYp4z8wKgrqI2ZsDy2yC_52XpT4Zgt0pntmjYrPP0xF5cfa3BR8UNcshIxBYHS9rpza85medekQ5"
    "xdgqJZH0EKnukUmqzLBeH_S73rakOlu2JoD7K-_Zw",
    NULL,
};
const char *const edgefx_text_aud_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOjEyMywiZW1haWwiOiJhbmFAZXhhbXBs"
    "ZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5u"
    "ZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIn0.YfB2sJFhsglSSFUDDgTtrSeNZn5hw4ZcxUjVti9hs_ke3fDa"
    "JZqhQA0vXl41QPOVMPS6RYMBQZVZTV8QfvpHhYokhWxHEp_RcS1oZBFabK1hrTXN-OykkezarQ07IHw14oOSKSf_C8W6s2s50DDb"
    "ATqwbUeRhQkjUPA2zLq9ofrjYMFGCTSoC6ZO9Kz3oEanaDQ0FQ008uPk-37o8pB3XbJO9trsvI89gkh1afUwL26fqbRs4Z-jlIMy"
    "YaAHTkpLDCkBYy9hAK9l2nQ617Pl2_wFESpqsaISNqOJ-auj8XyF5-ojOjx3Ldeil9zaLz-JOIDSAJwDCXmvdh0PqXS4uQ",
    NULL,
};
const char *const edgefx_text_aud_object[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOnsiYXVkIjoiMGYxZTJkM2M0YjVhNjk3"
    "ODg3OTZhNWI0YzNkMmUxZjAifSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2"
    "NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJl"
    "In0.X6P5iK5g3annOtHb0fyWsDvRbfXMwWrR1DCArWcWN_snvN_giRmlevE16r2rEKopLU85zXCBbtsZZdRGsRhB5JhTi51ffEh8"
    "2M-jQ8Leg34T6LOIenQKZnwEZqxgQqgNQ7tqjQTX_FuRhCd_Lu5yo22X4mi6oGZq7FSsbzL5jlhKpZ0vS--V4vLdwvI7Re8meZxy"
    "83wa6XVXLWEUNGyVIQPPxDY3gBqhyVtee3spWanQvWxuPJ6Cq8rs3en2s3Mn7BUKKYaTeikdan_q-WxuSLPP9NBcMcNpnYNzFy_U"
    "1siv2jqgB1k_xD1KEw0aYKjlOltbay4QxfG4he5y36hnFA",
    NULL,
};
const char *const edgefx_text_exp_missing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJpYXQiOjE3NjQ5NjQ4MDAsImlzcyI6Imh0dHBzOi8vY2x1"
    "Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.gQ3J7mZt3BBJsDNX4Viq8P9Lkqv"
    "bTGwnTIzg4mU5X61I8gvtmN7vrGZadZYHsF_3GsovoFfF0-7qWf9OlCN5Ze4C-1EP8ioCFzV8ZWl7a73YycGcqDEYPsf04MbHLXD"
    "hFU4uIxUCIFxklZUZ-q6UzB-vqD4_9d3BYhs1heIDWXLgM7z4woj_9ckBwf0GbY5uhcRMaT9Zpo7B8qOyBn9cEs6sJo905PD10Zt"
    "Pi99tCf-3drziZzg4bL1iI3VZNhqkFxq6mRpZP1CwM4xM7XHlq0qhgz9pQCP5AJu0_961UyusTJ0zirP4KH9ZZrBJvncOCOh5mfK"
    "NqXcLHpCubV443A",
    NULL,
};
const char *const edgefx_text_exp_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwiZXhw"
    "IjoxNzY0OTY1NDAwfQ.Wl4uhRRbWY8Qtfx0ArZUn9JHH3E2NEKJJ_2zZkCTa0x4k0P6Ay_cWWRJD2Cef4MNOlFBoNnKanul4mUC6"
    "Eja20n3H-LgK6FIYzqloUdOjjtGRqZUGo0x-pHx5_TayAZ79bSjCPkaaidzPHqIwxb4nZB6qs1doL0eXn572VIxFaBfB_o9afjcB"
    "YozSjklT6qF5peXo0XsUNLM0li1GG1wpQg7w8Oa3rbwJgpn0MOu9nIWlOCpHxZ6QikDUFSzGGv7CfZwcYoN57TXBW_Uw1sp-srQ-"
    "irvJkpWGr8HiFXByloOmAdSyPy1FlDez0uA3_x4qMPjtMP9Hi5kGkRonhoPOw",
    NULL,
};
const char *const edgefx_text_exp_string[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOiIxNzY0OTY1NDAwIiwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.K"
    "Ig-ALkM1F43f3Tg4Q2APByo5XSwUTd3cL4l1TklCkSPeVuFcgHvV3oQ0zuUks-Fp9fPPNFMd0Eh2QuM94zzbrIwI3Qf-H6UtaSy7"
    "xrb_NZD1DO4LRZD85Pxz67yHmk5cMsBOm8xAhAqYN3UdUkwwI76XGSEFXdZLV-QS2qlfcNO8IGHZVsvjVpUfo5VF2qlt8HBnayPv"
    "n63hlLzCFMpkx3nmZH73yYKTRsqI6EXnSnSIeUteQGjUhj_NAlFAMn8cxf_utpvCYGdGQyZP6siI36nkITx-mXyuVnpKCHq2jQ-d"
    "Gbqq3Bzdd-KEl4LOSf6I-gGkSYVMX70FoujKFODQA",
    NULL,
};
const char *const edgefx_text_exp_float[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjEuNzY0OTY1NGU5LCJpYXQiOjE3NjQ5NjQ4MDAs"
    "ImlzcyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.dgW"
    "28cbFK71fMG3Ci0IOgV6DqeSz8O5SZ2v0Ig_31862nBJ2yktydBvd4Fn5KwQMwoBgmY7Hh0zX_364VvSrxirXIu_f7KUXqRVuGU6"
    "8Sy9G-kzN7P1CfKkrRY6EzyRqyoZfgdqyHK1FkaSfJ6um8e1_8ti5ApE3fHDfbWXp8vQhkCA4S6TyPQ0cnoBwzcADgqzTS2sxHnO"
    "J_HnXz0-7YHUEc431L5GjR0RWGHY2zt2K3WH86q6WA0KjjqnMU01AyRIjpkQDBq8hy23gXoPpYvPiyegvcono28E4dyAQ5tAI5W6"
    "D_2gIoSTqODxSCgv7S5KnlqKY8zkCCcnmr10XRw",
    NULL,
};
const char *const edgefx_text_exp_decimal[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAuMCwiaWF0IjoxNzY0OTY0ODAw"
    "LCJpc3MiOiJodHRwczovL2NsdWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.e"
    "ppp7QZ_nZXUFyQY1Y4tNA18D2dKaBWqOMe2H1idp7d8inf7xOykGPNi7hyvF__sIsxBEB6saBrKWr2Xya73FMQqiP8wais0GWZGs"
    "qPocmiWY5SSFmXUCatcJL_rncSS8sEiL4bfipbGKx9aUfsJn-HWe6PE3EgNe7wiYe-AZ6msdktFBYY75kZDM9DMm_G4s__Jme3nw"
    "X18CsS9uN43QtpoBxwe-dpL_MUiXax-tFM-GsKF0hH-6q8cGKvGPVeXlZ-Ry5C0aa-nMvgAsc_YYX1uA1uIgVLu1lytmdX2zmP6_"
    "m5w_cyn8nBXg2-LD3BDvVk9kNgMuyVuRmp75y59YQ",
    NULL,
};
const char *const edgefx_text_exp_too_big[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjkyMjMzNzIwMzY4NTQ3NzU4MDgsImlhdCI6MTc2"
    "NDk2NDgwMCwiaXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQw"
    "YzJlIn0.mcyHHFITTyF5yMoPB_9WbysHKEXjzHejXmjUuLPWCT0oByM7XJiiTM3Oqzg4Ba8EVdMRzvPaiKmjJ0pZEyWzi5ZfYsV4"
    "g2WGAcyoOugpgd7E85QVwlfx7A_su5Kn7iUwdyGsBYhdk8iTsCyru8Iv1WuOPu6B58ZDZPjsqY1UlY61F2QjU4r0cImBtYgyObzk"
    "6HX9IGl9b1gs7axZ-1WqWXOVIDmaCGOMUF5hO156f9hE7ojcTBq409wLGlwZDD75ihD4RY4hMn-0YmOlDWn5cYr4yZFcE1IEocM5"
    "jIle2YuO6oik_ZhWC-LP6a2wiXl4mpYuxaI9b1o_m-geov_w9A",
    NULL,
};
const char *const edgefx_text_nbf_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwibmJm"
    "IjoxNzY0OTY0ODAwfQ.qzyZDbGBhGAUG8gEd3gUg_wqz4JO7RUDB37-wMLs3EWtYA6uL0QoRdXEYdRoMqxdJkVfgFB4d5oCj2s_o"
    "59jZtCedLMWI9Tuv6JLtDMLCCKPR2o6T6cnGBVuOislmkuSXq9TqGG0hHbzpOqocgDnpPw1Fn6C2kPcIpSIl9PsZ_VAgNNpZLcO2"
    "3W142z_akSD9sS8GLxnIpQHoLPXURr7EcpsWWkLL-Y_RlLajpy5FT3zSRWYkGI9YJnSeBWlEk6a5ZUgRbvO3CJ0PmGABgrZVO1HE"
    "tyhRKRiGvxVyR1mw2iiuQWQYErvwflVpzlifodCdc43UeItZ0wEcpBoVBl4pg",
    NULL,
};
const char *const edgefx_text_nbf_string[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOiIxNzY0OTY0ODAwIiwic3ViIjoiNmIxZDBjMmUifQ.Z"
    "3CPhWIR1cmER8-5c2-_ous3PTbP5ZPxFMXM7HiexkzEWkawB_X6VwIb3SxFSxKYCiWhVSKTeEA6FCybl0AzkKIGlU_MuuOgg9cAV"
    "gTkN45aw6ZFUAnOxN3o4GfmHD0rA-nSi1SzdS6Y5jyQm2UXR-LrnucyXobKl_9JFC5Q7PClR-rTxYFZ_LK6hfIfJedqbo6DEslOE"
    "sYaWort71laWhLh8ei9pcETVJBwdFBsGWRwfQIdMz0AMA5Nzluk46ZBo0yrdBDAQkGRpl_FugWWOGvbOfnGiw32oRXHWzqgdEH9u"
    "OjangXTc28phpPvjrOn4AMMDMvKXXTq0pSSOQ-2PQ",
    NULL,
};
const char *const edgefx_text_nbf_null[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOm51bGwsInN1YiI6IjZiMWQwYzJlIn0.bN3uIkRtJjLQ"
    "pSOXbTsLiXRXSPOFWI8S99-nGyhpzhxy7uSds8dZfhlC5pBNI8-wFqc7TbPgPvc5hRmYQnr900asJyhOdsbqW9t2f5DdkZbbz5G4"
    "7Zq4NwTSmCPqqV445WqCgMvvLnzv4SJQbrruGDNDZTg50zVlkriaK80M2QrhMpP8lWcpVgwfbRZvoISxv_ORWQ8Qu7UxZ-gRrgSb"
    "Ju5Q0LlMtMy85zNKQJuZM81kJTru_9fDaSNg_VuEqw1-TwQY79rkOxetqRS_WqAq0MZ327cbJNh0Pk_sqUaDv-eJcya3NXKJ5Zzb"
    "fYX7f6figz2sCMhG9ShLL1Rc9eUQLw",
    NULL,
};
const char *const edgefx_text_email_missing[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZXhwIjoxNzY0OTY1NDAwLCJpYXQiOjE3NjQ5NjQ4MDAsImlzcyI6Imh0dHBzOi8vY2x1Yi10ZWFtLmV4"
    "YW1wbGUubmV0IiwibmJmIjoxNzY0OTY0ODAwLCJzdWIiOiI2YjFkMGMyZSJ9.K7EeAT9BPrxrL9_XDxGNBUs1idMGXkvbYQex_D6"
    "Pqm7313CPO19ZKTlwDvPfwJOpXinNrQfDl-6WvwULkOcsBq9IJkVZAKnAKCw7oQyIlsjt2z7-dXTCidjAoOOEZAHCoOquBJB0et7"
    "2oc8NJc-L02uGsuOqQkha86qu5KgnYiT2QXhcoqqFf4FFO_TzaHbP_O06JZCS7_lkJ0Z-8t1OO17hDyl8-fX_6aX2CSUF3ypgt92"
    "TeiTgxvZsjBncO5xizBvtDJ0vENktDScRVFvhl3TVnM0KcsdAoLVVWr_ItU6PIfldc4Cu-jTn6bxcET8IhMrgBuuBXYxXyGp4FyN"
    "w1w",
    NULL,
};
const char *const edgefx_text_email_twice[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFAZXhhbXBsZS5vcmciLCJleHAiOjE3NjQ5NjU0MDAsImlhdCI6MTc2NDk2NDgwMCwi"
    "aXNzIjoiaHR0cHM6Ly9jbHViLXRlYW0uZXhhbXBsZS5uZXQiLCJuYmYiOjE3NjQ5NjQ4MDAsInN1YiI6IjZiMWQwYzJlIiwiZW1h"
    "aWwiOiJib0BleGFtcGxlLm9yZyJ9.jiQpTPMR5MA9FwknvnRacaalUcP9abUkIo32FAFb6uSXpOiBEx10_jv1pjqxSsNs2dDhXRZ"
    "CLS_OPF_YZaYIuXRw0UZBgBVHbLh1uYNmE9D789YdlhfeLuXvha7nID9ZKC9MosFfg5XLg3bL09an1YMH_YYsF1XGI0MzrbW2UXS"
    "cJE81tA-mddhX29APjSP8JtxnfjcKX3eWCbPLkIdC8vpfuAaAU4sshh9LP7pUiMCu894SJ1wv_J0sstGJ6X0WTGleFqU-2AjE576"
    "61v5VT3rsKW4OKLRDSAhm-408CDrXUrY4yPK5xBNAJ4CC9RDHG2_OCWEHVbJZ0uWB_926jw",
    NULL,
};
const char *const edgefx_text_email_number[] = {
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVjMWYwZTdhIiwidHlwIjoiSldUIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZh"
    "NWI0YzNkMmUxZjAiXSwiZW1haWwiOjcsImV4cCI6MTc2NDk2NTQwMCwiaWF0IjoxNzY0OTY0ODAwLCJpc3MiOiJodHRwczovL2Ns"
    "dWItdGVhbS5leGFtcGxlLm5ldCIsIm5iZiI6MTc2NDk2NDgwMCwic3ViIjoiNmIxZDBjMmUifQ.XLwfpox9DPbf6TTE85By_QsBe"
    "avSEv7bPHoBpF40UvDBB5vLSc1982Mn8B-48arCQv_Z9KASnPpRjS4hkkDtoonsKlxQQ1rok0f-KrgFYeek_DaUJBDmnr-R_MLS2"
    "4YQm6aXkbv8S8fuKJGDQHeSgD-yIk_VZtbwPibYDHMDjNJSeX_9PZpN87pbdcdtnbH55WdKXK1EozSACE0Y-yFwyNDup-ebGDgws"
    "JI98zdH7_9ZunmfYnPrIlyS2aCmafAFoVsTOCVwGvY-XTGvNh_SNO2h3XHQOqaYakHfcBj7OQ4PV-JKSSPJKw0q4ldqmn9I1aM3u"
    "8BmnilL-Zx5pEPIXA",
    NULL,
};
