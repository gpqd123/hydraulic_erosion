# COMP5200M 项目最终证据评估（中文）

## 1. 结论先行

本项目目前已经具备一套完整、可追溯、可用于撰写论文的技术证据链：CPU
侵蚀模拟、交互式 Vulkan 渲染、真实 Vulkan compute 路径、严格输入处理、
自动化测试、CPU/GPU 数值对照、性能实验、参数敏感性、逐单元高度场对照、
Vulkan validation、安装后运行验证以及分层可复现性清单均已落地。

按 COMP5200M 评分标准进行保守审计后，各大项的“仓库证据就绪度”均达到
80 以上；若仅作为内部完整性指标按 rubric 权重汇总，当前证据覆盖度约为
**89.9%**。该指标不是学校成绩预测，也不
保证获得 80 分或任何具体等级；正式成绩仍取决于最终论文、学生本人对内容的
理解与答辩、独立贡献、模块格式要求和考官判断。

最终正式数据位于 `results/formal_20260811_r2`，绑定 Git revision
`e8f27b5e250083988700985d7c61493869bcc9f1`。r1 仅为已被取代的 pilot，
不得与 r2 合并或作为最终性能结论。

## 2. 正式证据摘要

- CPU workload scaling：3 组、30 行；中位时间从 `2.947 ms` 增至
  `106.531 ms`；最大相对 represented solid-mass error 为 `8.980e-9`。
- CPU 单因素敏感性：11 组、110 行；capacity、erosion、deposition、
  evaporation、radius 均有 low/high 对照；各组十次重复的 terrain hash
  稳定。
- CPU/GPU 对照：9 组、90 行；精确 40 列 schema；9/9 文件中 CPU/GPU
  height 与 droplet 四类 hash 均在十次重复中稳定。
- GPU 结果是负结果：CPU/GPU kernel ratio 中位范围为 `0.050x–0.065x`，
  0/9 达到加速；该串行、全局有序 GPU correctness baseline 约慢
  `15.5–20.2x`，不能称为并行或优化 GPU 算法。
- 最大 RMSE 为 `1.15516e-4`，最大单元高度差为 `0.00315666`，最大绝对
  represented solid-mass error 为 `0.00127359`，均通过预声明阈值。
- 代表性 128 x 128 / 256 droplets 高度场包含 16,384 个单元，RMSE 为
  `1.8957885e-6`，最大差为 `8.6784363e-5`。
- Debug CTest 4/4、Release CTest 3/3；compute validation 为 0 error / 0
  warning；renderer post-cleanup 运行 240 帧、exit 0、0 validation error；
  installed renderer 运行 60 帧、exit 0；installed GPU benchmark 验证通过。
- 完整性清单最终复核：RAW 27/27、ARTIFACT 62/62、ANALYSIS_SOURCE 4/4、
  BINARY 10/10 全匹配。measurement-time source 由 `SOURCE_SHA256.txt` 与
  Git revision 绑定，并已对该 revision 的 archive 完成 41/41 匹配；分析
  阶段的修订由 `PROVENANCE.md` 分层说明。

## 3. 按评分项的仓库证据就绪度

这里的分数只评价“仓库中是否已有足够、可核查的材料支持该评分项”，不是
对最终学校成绩的承诺。

### 3.1 Background research（权重 30%）：84/100

| 子项 | 就绪度 | 已有证据 | 尚欠内容 |
|---|---:|---|---|
| 面向非专业读者的目标与问题背景 | **88** | `docs/report/BACKGROUND_AND_RELATED_WORK.md` 区分 visual synthesis、interactive modelling 与 physical prediction；RQ1–RQ4 范围明确。 | 最终 Introduction 中用更短、更通俗的方式定义 height field、droplet model 与 Vulkan。 |
| 系统性的相关研究/文献综述 | **82** | `docs/research/SEARCH_PROTOCOL.md` 有数据库、检索式族、纳排标准和偏差控制；`LITERATURE_MATRIX.md` 有 15 个主要/权威来源。 | 学生需通过 Leeds 图书馆重新执行检索，保存真实导出、去重记录和 identification/screening/inclusion 数量。 |
| 对现有方法的批判性分析 | **89** | 已比较 height field、layered/voxel、grid/shallow-water、droplet、SPH 和 GPU shared-write 顺序问题，并讨论可迁移性限制。 | 最终正文保持按主题比较，不要退化成逐篇文献摘要。 |
| 法律、社会、伦理与专业问题 | **84** | 已讨论许可证、输入/图像来源、误导性物理声明、GPU 可访问性/能耗、AI 辅助；`docs/THIRD_PARTY.md` 有清单。 | 学生核对依赖 notice、最终图片/高度图来源、课程 AI 政策和声明格式。 |
| 需求、风险及可选 stakeholder/context study | **87** | FR-01–FR-07、NFR-01–NFR-09、claim gates 与风险登记完整；研究被合理界定为技术 artifact study。 | 不得伪造 stakeholder 访谈；只有新增 usability/realism 人类主张时才需伦理审批后的前瞻性研究。 |

判断：研究框架和批判性综述已经足够支撑高质量章节；当前主要上限是学校数据库
检索尚未由学生实际执行和导出，而不是缺少技术文献方向。

### 3.2 Methodology（权重 20%）：91/100

| 子项 | 就绪度 | 已有证据 | 尚欠内容 |
|---|---:|---|---|
| 设计与理由 | **94** | `METHODOLOGY_AND_DESIGN.md` 和 `ALGORITHM_AND_ARCHITECTURE.md` 解释单层高度场、fixed tick、mass ledger、ordered GPU baseline、时间边界和同步选择。 | 学生需能用自己的话解释为何当前 GPU 保持串行顺序。 |
| 软件管理与良好实践 | **87** | CMake presets、模块化 targets、自动测试、install、shader dependency、Git `e8f27b5…` 及分层 hash/provenance 完整。 | 早期开发历史不能追溯；学生从现在开始保留真实 commits，并诚实说明，不得补造历史。 |
| 数据收集与准备 | **95** | exact commands、environment、power scheme、warm-up、repetition、raw/analysis/binary/source manifests、固定种子和严格 PGM 输入均已保留。 | 外部高度图若进入论文，需学生补来源和许可证。 |
| 架构图与文字说明 | **94** | CPU interactive、paired reference、GPU、renderer 与 evidence flow 均有图示和文字；算法状态转换有映射。 | 最终论文中挑选必要图并编号引用，避免堆叠实现细节。 |
| 项目管理方法 | **83** | `PROJECT_MANAGEMENT.md` 将甘特图与恢复后的增量/exit gates 对照。 | 只能由学生写真实 plan-versus-actual 反思、延期原因、范围收缩和个人决策。 |

判断：方法、实验设计和可复现性证据强；主要短板只剩无法由仓库替代的历史过程
与个人反思。

### 3.3 Implementation and validation（权重 20%）：95/100

| 子项 | 就绪度 | 已有证据 | 尚欠内容 |
|---|---:|---|---|
| 完整 artifact 与适当验证 | **97** | CPU solver、交互渲染、GUI presets、真实 compute dispatch/readback、Debug 4/4、Release 3/3、双 Vulkan validation、安装后 benchmark/renderer smoke。 | 可选增加 resize/minimize/restore 和缺资源负向测试。 |
| 实现选择及论证 | **94** | 梯度、速度/重力、capacity、erosion/deposition、evaporation、termination、outflow、固定 tick、同步与时间边界均有 equation-to-code 说明。 | 最终论文明确 interactive CPU 与 paired CPU 是不同 workload contract。 |
| Unit tests / known-result 或等价验证 | **95** | P2/P5 8/16-bit/CRLF/truncated、参数边界、frame partition、reset、dynamic cap、minimum terrain、outflow、NaN/非负、mass 和 CPU/GPU bounded equivalence。 | 可选加入一个手算的微型 erosion/deposition transition 及所有 termination reason 的独立测试。 |
| 理论推导或复现 | **87** | bilinear sampling、droplet transition、lifecycle 与 mass ledger 方程映射到 CPU/shader；解析平面采样有测试。 | 当前复现的是本项目软件规格，不是已发表物理模型；论文必须保持该边界。 |
| 技术挑战与复杂度 | **97** | Vulkan 1.3 rendering/compute、同步、descriptor/buffer、timestamp/readback、matched CPU oracle、数值比较、严格 I/O、实验/分析工具形成完整链路。 | 答辩重点应放在 ordering、synchronization、mass accounting 和公平对照，而非 Vulkan boilerplate。 |

判断：这是当前最强项。必须避免把“使用 compute shader”误写为“已经并行优化”或
“已经 GPU 加速”。

### 3.4 Results, evaluation and discussion（权重 20%）：94/100

| 子项 | 就绪度 | 已有证据 | 尚欠内容 |
|---|---:|---|---|
| 合适的技术/用户评估 | **96** | 230 行正式数据、九组 matched comparison、11 组 sensitivity、field export、validation、install smoke，且原始数据/分析均可追溯。 | 当前 RQ 不要求用户研究；不得补造问卷。 |
| 结果与目标/RQ 的直接联系 | **95** | `RESULTS_AND_DISCUSSION.md` 按 RQ1–RQ4 组织，逐项引用正式 artifact，并区分两个 CPU contract。 | 最终 Conclusion 保留相同 RQ 编号和证据边界。 |
| 定量结果、结论与未来工作 | **97** | 时间、throughput、RMSE、max diff、mass error、hash、sensitivity effect、spatial difference 和负 GPU 结果均有表/图；future work 有优先级。 | 不得把单机结果推广到其他 GPU 或并行算法。 |
| 性能、复杂度和准确性分析 | **96** | mean/median/SD/min/max、kernel/end-to-end、CPU/GPU ratio、CPU scaling、敏感性和逐单元误差图完整。 | 若声称分辨率因果效应，需要新的 factorial study；现有 CPU scaling 是 combined workload。 |
| 可选 human evaluation 的处理 | **84** | 没有伪造参与者数据，并明确技术 RQ 不需要用户研究。 | 只有新增 usability/preference/realism 主张时才做伦理合规的前瞻性研究。 |
| 模型与理论/已知结果对照 | **88** | matched CPU/GPU 复现同一声明状态转换，并明确排除跨论文硬件性能直接比较和物理预测。 | 可选加入小型解析 transition；不得声称真实地貌预测。 |

判断：正式评价已经完成，且负 GPU 结果具有研究价值。最重要的表述是：当前
ordered GPU baseline 在本机慢于 matched CPU，但它提供了可重复、race-free 的
correctness oracle，并为未来 batched parallel design 建立基线。

### 3.5 Presentation（权重 10%）：87/100

| 子项 | 就绪度 | 已有证据 | 尚欠内容 |
|---|---:|---|---|
| 清晰、简洁、准确的写作 | **88** | Background、Methodology、Results/Discussion 已形成连贯英文草稿，术语和限制一致。 | 学生需在最终合并时去重并作全文通读。 |
| 合适的技术/学术语言 | **90** | 正确区分 represented solid mass、visual heuristic、deterministic correctness baseline、kernel 与 end-to-end。 | 按模块规定统一语态和参考文献风格。 |
| 图、表、附录有效 | **93** | 架构图、证据表及 CPU scaling、kernel time/ratio、sensitivity、heatmap、cross-section 六类正式图已生成并在正文解释。 | 最终 PDF 中编号、交叉引用、单位、字号和颜色可访问性需人工检查。 |
| 结构与长度符合要求 | **82** | `REPORT_ASSEMBLY_GUIDE.md` 已映射 Introduction 至 Appendices。 | 学生确认官方模板、word limit、封面、declaration、提交格式和 deadline，并完成最终 PDF。 |

### 3.6 Competency in English（pass/fail）：86/100 证据就绪度

当前英文材料段落结构、连接、学术语气、术语控制和限定性表达均为正面证据。
但 pass/fail 只针对最终提交版本。学生必须完成全文 proofread、参考文献一致性、
图注/表注检查，并确保每段内容能由本人理解和解释。

## 4. 与理想甘特图的完成度对照

| 甘特图阶段 | 当前判断 | 证据/缺口 |
|---|---|---|
| Theory / reading | **基本充分** | 协议、matrix、related work 已有；欠学生正式数据库导出与真实 screening counts。 |
| Vulkan environment / pipeline | **充分** | renderer 与 compute validation 均为 0 error；安装后 renderer/benchmark 可运行。 |
| Heightmap input / mesh | **充分** | 严格 P2/P5、8/16-bit、CRLF、truncation tests 和 procedural fallback。 |
| Droplet physics | **充分** | spawn、gradient、gravity/speed、fixed tick、reset、finite/non-negative、outflow 已实现并测试。 |
| Core erosion algorithm | **充分** | capacity、erosion、deposition、evaporation、radius、mass ledger 及 sensitivity evidence。 |
| Validation / debug | **充分** | Debug/Release CTest、CPU/GPU verify、双 validation、before/after renderer audit trail。 |
| GUI / tooling | **技术上充分** | presets/parameters/diagnostics 与 60-frame installed run；欠最终有目的的截图和人工 checklist。 |
| Data / benchmark | **充分** | r2 正式矩阵、原始 CSV、分层 hashes、analysis、fields 和图表完整。 |
| Writing / finalisation | **大部分完成** | 分章节英文稿与评估材料齐全；最终模板、个人反思、引用、proofread 和 submission 仍由学生完成。 |

## 5. 只能由学生完成的事项

以下事项不能由代码仓库或自动生成材料替代：

1. 通过 Leeds 图书馆/学术数据库实际执行检索，保存真实导出、去重文件和筛选
   数量，并逐条核对 bibliography。
2. 写个人真实的项目管理反思：原计划与实际差异、延误、范围收缩、关键决策、
   学到的内容和个人贡献；不得补造 Git 历史或日期。
3. 确认模块官方模板、字数、封面、声明、参考文献格式、提交文件和 deadline。
4. 核对第三方依赖、外部高度图、截图和图表的许可证/来源。
5. 查阅当前课程与学校的 AI 使用政策，作出所要求的真实声明。
6. 用自己的话审阅全文，确保能解释算法、Vulkan 同步、测试阈值、实验公平性、
   负 GPU 结果和 validity threats。
7. 完成最终 proofread、图表编号/交叉引用、PDF 渲染检查和答辩准备。

## 6. 最后修改优先级

| 优先级 | 建议 | 完成标准 |
|---|---|---|
| P0 | 完成正式文献检索与引用核验 | 有真实 export、去重/筛选数量、最终 bibliography。 |
| P0 | 组装官方论文模板 | 所有章节、图表、引用、declarations 和 word count 通过检查。 |
| P0 | 写个人反思与 AI 声明 | 内容真实、符合政策、本人可解释。 |
| P1 | 选择 4–6 张最有信息量的正式图 | 每张图在正文被引用，说明 RQ、配置、单位和限制。 |
| P1 | 准备演示/答辩 | 能现场解释为何 GPU 较慢、为何结果仍有价值、哪些结论不能提出。 |
| P2 | 只在扩大主张时补实验 | 若要声称跨设备、全参数或物理真实性，才增加新实验；否则保持现有边界。 |

## 7. 可安全写入最终论文的核心结论

本项目实现并验证了一个交互式 droplet-based terrain erosion artifact，
同时建立了 matched CPU reference 与真实 Vulkan compute correctness baseline。
在声明的单机和九组配置范围内，两后端满足预先规定的数值、生命周期和质量账本
阈值，并具有稳定的后端内输出 hashes。正式数据没有显示 GPU 加速：全局串行、
确定性 GPU baseline 的 kernel 中位时间约为 matched CPU 的 15.5–20.2 倍。
这一负结果量化了保留 in-place droplet 顺序的代价，并说明未来并行实现必须采用
明确的新语义及新的 matched CPU oracle。上述证据支持软件正确性、可重复性、
参数响应性和本机性能结论，但不支持物理真实性、地貌预测、用户偏好或一般化的
GPU 性能主张。
