# 旧版 TCP 命令对照

客户端 40 个请求名，服务端 32 个分支，双方同名 32 个。

由 `python3 tools/legacy_contracts.py` 生成。行号对应 Login3 下的 cpp 和 Login3ServerWinForm/NetworkServer.cs。仅扫描常见单行请求字面量与分发条件，动态拼接、注释和未调用代码可能影响结果。同名不代表参数一致或可用。

| 命令 | 客户端位置 | 服务端行 | 状态 |
|---|---|---|---|
| `ADMIN_UNLOCK_USER` | User.cpp:3261 | 1716 | 同名 |
| `CHANGE_PASSWORD` | User.cpp:1555 | 1168 | 同名 |
| `DAC_CHECK_PERMISSION` | DACClient.cpp:413, DACClient.cpp:463 | 1356 | 同名 |
| `DAC_CREATE_RESOURCE` | DACClient.cpp:87 | — | 仅客户端 |
| `DAC_DELETE_RESOURCE` | DACClient.cpp:99 | — | 仅客户端 |
| `DAC_GET_ACCESSIBLE_RESOURCES` | DACClient.cpp:227 | — | 仅客户端 |
| `DAC_GET_OWNED_RESOURCES` | DACClient.cpp:196 | — | 仅客户端 |
| `DAC_GET_RESOURCE` | DACClient.cpp:110 | 1385 | 同名 |
| `DAC_GET_RESOURCE_LOGS` | DACClient.cpp:679 | — | 仅客户端 |
| `DAC_GET_USER_INFO` | DACClient.cpp:596 | 1669 | 同名 |
| `DAC_GET_USER_LOGS` | DACClient.cpp:712 | — | 仅客户端 |
| `DAC_GRANT_CAPABILITY` | DACClient.cpp:287, FilePermissionManagerDlg.cpp:299 | 1456 | 同名 |
| `DAC_GRANT_PERMISSION` | DACClient.cpp:263 | 1419 | 同名 |
| `DAC_REVOKE_CAPABILITY` | DACClient.cpp:311 | 1494 | 同名 |
| `DAC_REVOKE_PERMISSION` | DACClient.cpp:334 | 1519 | 同名 |
| `DAC_SET_PUBLIC` | DACClient.cpp:522 | — | 仅客户端 |
| `DAC_SET_SECURITY_LABEL` | DACClient.cpp:536 | 1562 | 同名 |
| `DAC_SET_USER_LABEL` | DACClient.cpp:556 | 1604 | 同名 |
| `DAC_SET_USER_ROLE` | DACClient.cpp:576 | 1624 | 同名 |
| `DAC_TRANSFER_OWNERSHIP` | DACClient.cpp:510 | 1540 | 同名 |
| `FILE_CREATE` | FileManagerClient.cpp:83 | 1212 | 同名 |
| `FILE_DELETE` | FileManagerClient.cpp:219 | 1279 | 同名 |
| `FILE_EDIT` | FileManagerClient.cpp:202 | 1260 | 同名 |
| `FILE_INFO` | FileManagerClient.cpp:336 | 1330 | 同名 |
| `FILE_LIST` | FileManagerClient.cpp:236 | 1297 | 同名 |
| `FILE_PERM_ADD` | FilePermissionManagerDlg.cpp:196 | 1828 | 同名 |
| `FILE_PERM_LIST_ALL` | FilePermissionManagerDlg.cpp:97 | 1800 | 同名 |
| `FILE_PERM_REMOVE` | FilePermissionManagerDlg.cpp:250 | 1851 | 同名 |
| `FILE_READ` | FileManagerClient.cpp:104, FileManagerClient.cpp:154 | 1242 | 同名 |
| `FORGOT_PASSWORD` | User.cpp:2678 | 945 | 同名 |
| `FORGOT_PHONE` | User.cpp:2709 | 991 | 同名 |
| `GET_ACCESS_MODE` | DACClient.cpp:661 | 1660 | 同名 |
| `GET_ALL_USERS` | User.cpp:355 | 1738 | 同名 |
| `GET_LOGIN_CHALLENGES` | User.cpp:2267 | 852 | 同名 |
| `GET_PENDING_USERS` | User.cpp:410 | 1768 | 同名 |
| `LOGIN` | User.cpp:2384 | 1037 | 同名 |
| `REGISTER_CHECK` | Login3Dlg.cpp:1524, User.cpp:2614 | 882 | 同名 |
| `REGISTER_FINAL` | User.cpp:3434 | 902 | 同名 |
| `TEST` | NetworkManager.cpp:349 | — | 仅客户端 |
| `VERIFY_PASSWORD` | User.cpp:1140 | 1131 | 同名 |
