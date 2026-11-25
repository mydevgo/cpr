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

## 构建与兼容

新增错误传播和运行库导出要求头文件与 DLL 配套重建。消费方必须重新编译链接，不承诺与旧 DLL ABI 兼容。此补丁不改变 curl 基线，不替代调用方的 TLS、代理、URL、取消和限额策略。

`CPR_BUILD_QT_HTTP_SAFETY_TESTS=ON` 只用于隔离故障测试，必须同时关闭 `CPR_ENABLE_INSTALL`。故障控制仅编译进测试 DLL，控制头不安装；正式包显式关闭该选项。`test/qt_http_safety/verify_setup.py` 使用回环计数服务，按子进程记录退出码和实际请求，Release 检查不依赖 assert。
