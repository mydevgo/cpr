# Qt HTTP 安全补丁

基线为 cpr 1.15.1。补丁版本由安装头 `CPR_QT_HTTP_SAFETY_VERSION` 和 DLL 导出的 `cpr::GetQtHttpSafetyBuildId()` 标识。运行标识包含 `1.15.1+qt-http-safety.1` 及配置时的完整源码提交；正式开发包必须从干净的补丁提交重新配置、构建，记录头文件、导入库与 DLL 的 SHA256，不能只根据上游版本号判断安全能力。

## 请求准备失败

`cpr::SetupError` 继承 `std::runtime_error`，仅包含 `SetupStage`、原始 `CURLcode` 和相关 `CURLoption`。`what()` 为固定文本，不包含头值、认证、正文或文件路径。调用方应在请求执行边界捕获并区分准备错误与传输结果。

| 阶段 | 场景 |
| --- | --- |
| Handle | easy handle 创建失败 |
| Option | Session 初始化、设置选项和各方法内部准备时 setopt 失败 |
| Header | 请求头或解析列表追加失败 |
| Mime | MIME 初始化、添加部件、类型、名称、文件、数据或流回调设置失败 |

头列表和 MIME 先在局部资源守卫中构造，完全配置成功后替换 Session 持有的资源。准备失败立即抛错，不发送字段缺失的请求。对象可安全销毁；调用方不能将部分配置失败的 Session 当成已经完整应用新参数，推荐销毁后重建。成功请求保持上游语义。

## C 回调边界

Session 为普通读写、响应头、默认字符串、文件下载、进度/取消、调试及 SSE 回调持有稳定上下文。流式 multipart 的读/定位也共享该次传输的首个失败记录。每次准备请求重置状态，`Complete` 和 `CompleteDownload` 将它写入新增的 `Response::callback_failure`，原 `Response::error` 保留 curl 传输结果。

| CallbackFailure | 含义 |
| --- | --- |
| None | 未记录本地回调故障；用户返回中止仍可有 curl 错误 |
| Exception | 用户回调或默认字符串接收器抛异常 |
| SizeOverflow | size/count 乘积或文件流长度不能表示 |
| InvalidReadSize | 读回调报告长度超过提供容量 |
| FileWrite | 文件流 failbit/badbit 或写入抛异常 |

所有 C 入口在触碰数据前检查长度，并隔离 C++ 异常。读失败返回 `CURL_READFUNC_ABORT`，头/写失败返回零，进度失败返回 1。调试回调异常只隔离并记录；curl 不保证根据调试回调返回值中止，所以该场景允许 curl 成功与本地回调失败同时存在。原 `cpr::util` 回调签名保持不变，也执行安全边界；其旧签名没有状态参数，独立调用时不提供 Session 的失败记录。

## 构建与兼容

新增错误传播、Response 字段、Session 内部状态和运行库导出要求头文件与 DLL 配套重建。消费方必须重新编译链接，不承诺与旧 DLL ABI 兼容。此补丁不改变 curl 基线，不替代调用方的 TLS、代理、URL、取消和限额策略。

Schannel 不支持 `CURLOPT_SSL_VERIFYSTATUS` 的 OCSP stapling 选项，设置为关闭也返回 `CURLE_NOT_BUILT_IN`。`SetSslOptions` 只在实际后端为 Schannel 且 `verify_status=false` 时跳过该项；显式启用仍执行受检查的设置并报错。证书链与主机名校验配置保持原语义，其他 setopt 失败不会被忽略；其他 TLS 后端仍明确应用此选项，包括关闭值。

`CPR_BUILD_QT_HTTP_SAFETY_TESTS=ON` 只用于隔离故障测试，必须同时关闭 `CPR_ENABLE_INSTALL`。故障控制仅编译进测试 DLL，控制头不安装；正式包显式关闭该选项。`test/qt_http_safety/verify_setup.py` 使用回环计数服务，按子进程记录退出码和实际请求，Release 检查不依赖 assert。
