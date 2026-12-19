# 架构决策记录

ADR记录已发生的决策及原因，不把候选当批准清单。当前已有C17基础工程及Core/Backend/Platform切片；“已接受”只表示有依据的决定，不表示对应模块、平台或第三方协议已实现/验证。用户明确要求有清楚决策直接参考Pi/OMP、不反复询问；据此收敛的决定记录来源和偏差，不将未知实现冒充已知。

## 当前记录

| ADR | 状态 | 依据与边界 |
| --- | --- | --- |
| [0001：ISO C17](0001-use-c17.md) | 已接受，既有决策追记 | 总规范的语言定位与 C17 工程要求；不宣称工具链矩阵已验证 |
| [0002：前后端分离与 Runtime 无关核心](0002-runtime-agnostic-boundaries.md) | 已接受，既有决策追记 | 总规范明确的分层、接口、事件驱动与初期进程内通信；不批准具体库或线程拓扑 |
| [0003：可追踪分层日志](0003-traceable-logging.md) | 已接受，用户要求评估后采纳 | 显式上下文、诊断链路、请求响应边界及 C17 适配；不选定日志库、存储格式或远端后端 |
| [0004：执行与Session边界](0004-execution-and-session-boundaries.md) | 已接受，边界决策 | 用户指定Autorail/Pi参考；不批准具体线程库、容量或Runtime适配 |
| [0005：请求事件交接](0005-request-event-handoff.md) | 已接受，语义决策 | 用户指定参考Pi/OMP；实际等待与取消区分、终态/OpenView/退订合同；不批准容量数值 |
| [0006：有界容量基线](0006-bounded-capacity-baseline.md) | 已接受，工程起点 | 双限、保留/关闭、预算；后续模块逐项边界验证，不是吞吐/SLA |
| [0007：权限模式与执行边界](0007-permission-enforcement-boundaries.md) | 已接受，语义决策 | OMP式直接执行、明确规则/复用/失效；不虚称OS沙箱 |
| [0008：事务数据与配置](0008-data-and-configuration.md) | 已接受，§5 部分被0012替代 | SQLite3.54.1、CAS/一致备份、保存/生效分离；凭据后端现按0012 |
| [0009：UI与主循环桥接](0009-ui-and-loop-bridge.md) | 已接受，实测门槛未齐 | NAppGUI 正式入口；独立 LVGL 记录实验不替代三平台/IME/AT 验收 |
| [0010：本地结构化诊断](0010-local-diagnostics.md) | 已接受，选型/语义 | 系统随机身份、JSONL/yyjson0.13.0、配额/查询；logger仍未实现 |
| [0011：Runtime协议与顺序](0011-runtime-protocol-order.md) | 已接受，接入决策 | 首OMP18.18.0 RPCv2再Pi、调查目录/Native范围；真实握手非完整Adapter |
| [0012：普通SQLite JSON凭据](0012-sqlite-credentials.md) | 已接受，用户明确选择 | OMP18.18.0式明文JSON/TEXT；部分替代0008§5与架构敏感存储规则，不改变授权/不回显；实现证据见ENG-07-C |
| [0013：libcurl HTTP传输](0013-libcurl-transport.md) | 已接受，用户明确选择 | 固定libcurl8.23.0/Windows Schannel；替换资源验收失败的WinHTTP实验，接口与资源/TLS场景验收另计 |
| [0014：Aether框架与独立应用](0014-framework-and-app-boundaries.md) | 已接受，工程边界；迁移未执行 | Aether 交付框架；App 与各自组件工程独立，共仓不等于产品或依赖合并 |

当前规则维护在 [ARCHITECTURE.md](../ARCHITECTURE.md)、[INTERFACE_CONTRACTS.md](../INTERFACE_CONTRACTS.md)、[CODING_STANDARDS.md](../CODING_STANDARDS.md)；任务入口为 [AGENTS.md](../../AGENTS.md)。ADR 解释原因，不另建一套可漂移的详细规则。

## 状态与变更规则

- **提议**：存在实际决策议题及备选方案，尚未确认；不能作为实施许可。
- **已接受**：有明确批准或既有规范依据，记录来源和日期；不能伪造批准人或把推荐方案追认为已批准。
- **已拒绝**：记录不采用的理由，防止反复提出同一方案。
- **已替代**：链接后续 ADR，后续记录也指回被替代记录；保留历史理由，不将旧决定改写成新决定。

文件名采用 `NNNN-short-title.md`，编号不复用。记录至少包含状态、记录日期、决策依据、背景、决策、理由、替代方案、影响、风险与替代关系；追记须明确标注，不能把记录日期当作历史批准日期。

重大变更先说明取舍并由项目负责人确认，再将提议置为已接受，同步当前规范、接口与调用方。发现现行规范与 ADR 冲突时明确指出，不按文件时间自动推断谁覆盖谁。

## 尚无已接受决策的事项

UI具体发行依赖及完整实窗验收、libuv等异步库/原生调度实现、实际线程/栈平台配置、OS沙箱、其余Runtime精确版本、独立Backend/网络传输仍未在此获批。持久凭据已按0012选择普通SQLite明文JSON，系统安全存储/加密后端不再是待定前置；已收敛的数据/JSON、权限模式、容量与日志、首Runtime见上表。

不为每一个候选方案预建“已接受”ADR，也不为凑编号创建空提案。实际开始相关选型时，才形成包含可比较方案与证据的记录。
