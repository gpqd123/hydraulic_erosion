# COMP5200M 项目差距评估与修改建议

> **状态说明（修复前基线）：** 本文保留的是首次代码审计时的差距快照，
> 用于说明后续修复针对了哪些问题。其“GPU 侵蚀缺失”、测试范围、同步风险和
> 准备度判断已经不代表当前仓库状态，不能作为最终评估引用。当前逐项证据、
> 可信度和剩余操作请以 [`ASSESSMENT_EVIDENCE_MATRIX.md`](ASSESSMENT_EVIDENCE_MATRIX.md)
> 为准；正式验证与实验要求请以 [`VALIDATION_PLAN.md`](VALIDATION_PLAN.md) 为准。

评估日期：2026-08-11  
项目：Droplet-Based Terrain Erosion Simulator  
评估依据：当前代码仓库、用户提供的项目甘特图、`Marking Guidance for COMP5200M` 三页评分标准。

## 1. 评估边界

本报告只评价当前可见证据。仓库中没有发现论文正文、README、文献笔记、实验原始数据、结果图表或报告源文件；当前工作区中的 `.git` 目录也没有可读取的历史，因此无法验证实际提交物中的文献质量、写作质量和版本控制过程。如果这些材料保存在别处，相关判断应在取得材料后重新评估。

因此，本报告中的“评分档位”是风险判断，不是正式预测分数。代码能够证明实现活动，但不能替代评分中占 30% 的背景研究、20% 的结果/评估/讨论以及 10% 的呈现。

## 2. 执行摘要

当前成果已经形成一个可运行、可交互、带基础自动测试的原型，其准确定位是：

> 单线程 CPU 水滴式水力侵蚀模拟器，使用 Vulkan 1.3 渲染动态地形和水滴，并用 ImGui 暴露部分参数。

已经比较扎实的部分：

- Vulkan 初始化、交换链、动态渲染、地形网格和水滴绘制已经存在。
- CPU 侧已经实现双线性高度/梯度采样、随机水滴、惯性方向、重力加速、泥沙容量、侵蚀、沉积、蒸发、终止和流出统计。
- GUI 已能控制暂停、时间倍率、降雨率、活跃水滴上限及主要侵蚀参数。
- CMake/CTest 中已有测试目标；本次审计实际完成 Debug 与 Release 构建，两个配置的 CTest 均为 `1/1 passed`。测试程序输出为：

```text
terrain erosion tests passed
steps=160 eroded=0.895105 deposited=0.25331 massError=3.39746e-06
```

最关键的不足：

- 当前没有 GPU 侵蚀。唯一 compute shader 只写背景颜色，因此甘特图中的“CPU vs GPU benchmark”尚不能执行。
- 验证仍停留在基础软件不变量；没有参考结果复现、精度分析、参数敏感性、帧率不变性或 CPU/GPU 一致性数据。
- 没有可见的基准数据、原始 CSV、统计方法、硬件环境说明或结果图表。
- 没有可见的背景研究、设计论证、项目管理记录、论文正文和引用。
- 存在三项需要在展示/实验前修复的高优先级问题：动态降低水滴上限造成泥沙丢失、共享动态顶点缓冲的 CPU-GPU 并发访问风险、错误检查 swapchain present 返回值。

结论：作为“功能原型”，当前已经达到基本可演示水平；作为以 70% 以上为目标的 MSc 项目提交，证据链明显不足。当前最值得投入时间的是正确性修复、可复现实验和报告证据，而不是继续增加装饰性 GUI。

## 3. 与甘特图逐项对照

状态含义：完成 = 有直接代码证据；部分完成 = 有基础实现但缺验证或交付闭环；缺失 = 当前材料中没有可用证据；不可评估 = 可能在仓库外，但未提供。

| 阶段 / 任务 | 状态 | 当前证据 | 仍然欠缺 |
|---|---|---|---|
| 阅读论文并提取物理公式 | 不可评估 | 算法中存在 gravity、inertia、capacity 等常量和公式 | 没有文献、引用、公式推导、单位/归一化说明或“公式到代码”映射 |
| Vulkan 初始化与基础渲染管线 | 完成 | `src/vk_engine.cpp:32-69, 644-787, 1092-1143` | 仍需修复 present 返回值和动态缓冲同步问题 |
| Heightmap loader | 部分完成 | `src/terrain_erosion.cpp:49-73` 支持 P2/P5、8/16-bit PGM | 无样例文件、文件选择、导出、错误输入测试；仓库没有 `assets/heightmap.pgm` |
| 验证 I/O 并渲染 heightmap | 部分完成 | `src/vk_engine.cpp:872-912` 尝试固定路径并构造网格 | 默认会回退为 procedural terrain；UI 不显示实际数据来源；无 I/O 回归证据 |
| Droplet 结构与随机生成 | 完成 | `src/terrain_erosion.h:47-57`；`src/terrain_erosion.cpp:188-200` | seed 和降雨分布没有暴露；reset 后不能复现实验 |
| 梯度、重力和速度更新 | 完成（简化模型） | `src/terrain_erosion.cpp:120-134, 255-303` | 常量来源、量纲、简化假设和适用边界未说明 |
| 水滴移动可视化调试 | 基本完成 | `src/terrain_visualization.cpp:39-60`；`src/vk_engine.cpp:424-431, 915-972` | 无轨迹、方向、速度、泥沙/capacity 单滴诊断 |
| Capacity、侵蚀和沉积核心逻辑 | 完成（CPU） | `src/terrain_erosion.cpp:202-253, 289-303` | 需要理论/参考结果验证；不能称为 GPU erosion |
| 生命周期管理与调试 | 部分完成 | `src/terrain_erosion.cpp:213-223, 308-325`；GUI 有 reset | 降低水滴上限会无记账丢弃 sediment；边界和控制路径测试不足 |
| 确认核心物理模型 | 部分完成 | `src/terrain_erosion_tests.cpp:17-62` 检查梯度、可重复地形、侵蚀/沉积、平地和基础质量守恒 | 无已知结果复现、帧率不变性、参数网格、真实 heightmap 或 CPU/GPU 对照 |
| GUI 集成与参数暴露 | 大部分完成 | `src/vk_engine.cpp:424-469` | gravity、inertia、寿命、初始水/速度、seed、输入/输出路径尚未暴露 |
| 参数 presets 与 CPU profiling baseline | 很弱 / 部分 | 有 1x/2x/4x/8x 时间按钮和整帧时间显示 | 没有完整参数预设、simulation-only 计时、预热、重复实验、CSV 或吞吐量 |
| CPU vs GPU benchmark | 缺失 | 侵蚀入口为 `src/vk_engine.cpp:941-950` 的 CPU 调用；唯一 compute shader `shaders/background.comp:10-16` 只清背景 | 需要 GPU compute 路径、公平 workload、GPU timestamp 和对比数据 |
| 写作与最终整理 | 不可评估 | 仓库无写作材料 | 按当前日期，甘特图中 outline/literature synthesis 应已完成，Introduction/Related Work 应正在进行；当前没有可见证据 |

截至 2026-08-11，计划中应在 7 月底前完成的 Phase 7 数据/基准仍未开始形成证据；Phase 6 的 presets/profiling 也未闭环。这两项已经进入写作关键路径。

## 4. 按 COMP5200M 评分标准评估

| 评分项 | 权重 | 当前可见档位 | 判断依据 | 达到 70%+ 档位最少需要什么 |
|---|---:|---|---|---|
| Background research | 30% | 不可评估；若最终仍无材料则为 Poor | 没有项目目标/背景、系统文献综述、现有方案批判性比较，也没有法律、社会、伦理和专业问题讨论 | 系统检索与筛选方法；以一手/权威资料为主；比较 droplet、grid/pipe、CPU/GPU 方案；把每个公式和设计选择连接到文献；讨论数据/纹理许可、第三方依赖、可复现性和能耗等问题 |
| Methodology | 20% | Marginal 到 Adequate（约 40-55 档） | 代码有模块划分、CMake 和 CTest，但没有需求、设计理由、架构图、风险分析、实验设计或可验证版本历史 | 架构图与数据流；需求和成功指标；为什么用 Vulkan/CPU 或 GPU、为什么用该侵蚀模型；参数与单位；项目管理/风险回顾；可核验的版本控制证据 |
| Implementation and validation | 20% | Adequate 到 Good 下沿（约 50-62 档） | 核心 CPU 原型可运行且基础测试通过，但计划中的 GPU 路径缺失，验证面窄，并有高风险正确性/同步问题 | 修复 P0 问题；扩展自动测试；复现理论或已知结果；固定种子、固定 workload；若 GPU 是目标则完成 GPU 实现并验证 CPU/GPU 一致性 |
| Results, evaluation and discussion | 20% | Poor（当前 <40 档） | 只有一次测试输出和实时 UI 统计；没有实验矩阵、性能/精度/复杂度分析、结果图表或讨论 | Release 基准、重复试验及统计；质量守恒/误差/吞吐量/加速比；结果与研究问题逐项对应；限制、异常、未来工作 |
| Presentation | 10% | 不可评估；若最终仍无报告则为 Poor | 没有论文正文、图表、附录、引用和提交结构 | 清晰章节结构；有效图表及正文引用；统一引用格式；附录包含复现步骤、参数和补充结果；严格控制篇幅 |
| English competency | Pass/Fail | 不可评估 | 未提供英文正文 | 尽早做一次完整英文技术校对，确保段落衔接、术语一致和引用完整 |

这张表不应简单相加为最终分数。若仓库之外已经有一篇成熟论文，Background、Results 和 Presentation 可能明显高于当前判断；反之，如果当前仓库就是全部提交材料，则总体不及格风险很高。单看“Implementation and validation”子项，当前更接近 50-60 档，而不是 70+ 档。

## 5. 已经足够与仍不足的边界

### 当前已经足够支撑的主张

- “实现了可交互的实时 CPU droplet-based erosion prototype。”
- “使用 Vulkan 1.3 渲染被更新的地形和可见水滴。”
- “实现了高度/梯度插值、侵蚀、沉积、蒸发和生命周期。”
- “固定 seed 的程序地形可重复，基础质量守恒案例通过。”
- “用户可以实时调节主要侵蚀参数并观察统计量。”

### 当前证据不足、暂时不能写成结论的主张

- “侵蚀算法运行在 GPU 上。”
- “GPU 比 CPU 更快”或任何 CPU/GPU 加速比。
- “模型在物理上准确”或“与真实侵蚀一致”。
- “算法对帧率无关、参数稳健或可扩展到大地形。”
- “heightmap I/O 已充分验证。”
- “项目已被 thoroughly validated”或已经达到 rubric 的 70/80 档。

## 6. 关键技术风险与修改建议

### P0：展示和正式实验前必须修复

1. **降低水滴上限会破坏质量守恒。**  
   `src/terrain_erosion.cpp:153-156` 直接 `resize` 活跃水滴数组，被移除水滴携带的 sediment 没有沉积，也未计入 outflow；`src/vk_engine.cpp:451-452` 的 GUI 可触发。降低上限时应停止继续生成，让现有水滴自然结束，或显式完成每个被移除水滴并记账。增加针对该控制路径的质量守恒测试。

2. **动态地形/粒子缓冲可能被 CPU 和 GPU 同时访问。**  
   `src/vk_engine.h:72, 114-120` 使用两帧并行但只有一份共享 host-visible terrain/particle buffer；主循环在 `draw()` 等待 fence 前先更新缓冲（`src/vk_engine.cpp:412-415, 953-972`）。`vmaFlushAllocation` 不能代替生命周期同步。推荐为每个 frame-in-flight 使用独立动态缓冲；临时保守方案可以将 overlap 降为 1，但会削弱性能展示。

3. **swapchain present 检查了错误变量。**  
   `src/vk_engine.cpp:284-285` 将返回值保存为 `presentResult`，随后却检查 acquire 的 `e`。应检查 `presentResult`，同时处理 `VK_SUBOPTIMAL_KHR` 和其他失败结果。

4. **先决定项目范围。**  
   如果已批准的项目目标包含 GPU erosion 或 CPU-vs-GPU 比较，就必须加入真实 compute 路径；否则应立即把题目、aim、research questions 和甘特图回顾明确收窄为“Vulkan-rendered CPU simulator”。不要在没有 GPU 求解代码时用含糊措辞暗示 GPU 加速。

### P1：决定分数上限的验证与可复现性问题

5. **所谓 fixed-step 仍依赖外部帧分块。**  
   `src/terrain_erosion.cpp:317-325` 先按整帧 `deltaSeconds` 批量 spawn，再执行若干 fixed steps。相同一秒若切成 10 个 0.1 s 或 60 个 1/60 s，新水滴会经历不同数量的物理步，结果不一致。应把 spawn 事件放入每个 fixed step，增加“不同帧分块、相同模拟时间”的一致性测试。

6. **reset 不重置随机数状态。**  
   `src/terrain_erosion.cpp:176-185` 清状态但不恢复 RNG；点击 UI reset 后不会重复相同实验。应保存 seed、提供 `reset(seed)` 或重建 RNG，并把 seed 写入实验输出。

7. **输入边界和 PGM 解析需要补强。**  
   `src/terrain_erosion.cpp:46` 允许 2x2，但 `:191-192` 的随机生成范围对小于 4 的尺寸无效；P5 在 `:64` 只消耗一个分隔字节，CRLF 文件可能错位。增加 P2/P5、8/16-bit、CRLF、comment、truncated input、最小尺寸和 outflow 测试。

8. **着色器构建存在过期产物风险。**  
   根 `CMakeLists.txt:18-40` 定义了 `Shaders` 目标，但 `src/CMakeLists.txt:2-19` 没有让主程序依赖它，`simulation_uniforms.glsl` 也不是 vertex shader 输出的显式依赖。审计开始时 GLSL 源文件时间晚于已提交 SPIR-V；本次手动构建 shader 目标后产物已刷新，但普通 executable build 仍可能再次使用旧 SPIR-V。应加入 `add_dependencies(hydraulic_erosion Shaders)`、补 include 依赖，并让缺少 `glslangValidator` 时配置明确失败。

9. **compute 写背景后缺少明确的图像内存依赖。**  
   `src/vk_engine.cpp:162-169` 在 `vkCmdDispatch` 后直接开始将同一图像作为 color attachment 的动态渲染，attachment 又采用 LOAD；应添加 compute shader write 到 color attachment read/write 的 `VkImageMemoryBarrier2`，并匹配 stage、access mask 和 image layout。

10. **构造路径没有统一验证侵蚀参数。**  
    `src/terrain_erosion.cpp:139-166` 的构造器直接保存参数，而 clamp 只在之后调用 setter 时发生。公共 API 可传入负 rate、超过 1 的 evaporation 或非有限值。让构造器复用同一 validation，并测试所有参数边界。

11. **异常安全和发布打包不足。**  
    `src/main.cpp:5-10` 依赖手动 `cleanup()`；`src/vk_engine.cpp:32-71` 只有全部初始化成功后才标记 initialized，中途异常会绕过部分清理。发布目录也依赖固定的 `../../shaders/...` 与 `../../assets/...`，没有 install/package 规则。建议逐步改为 RAII，补齐 ImGui/SDL shutdown，将 shader/assets 复制到输出目录并从 executable-relative 路径加载。

### P2：性能和工具质量

- `src/terrain_erosion.cpp:225-250` 每次侵蚀动态分配 `std::vector<Cell>`；可复用 scratch buffer 或预计算 brush 权重。
- `src/terrain_erosion.cpp:322-324` 是单线程逐滴循环；报告中应给复杂度和扩展性分析。
- `src/vk_engine.cpp:943-954` 即使暂停也每帧重建全部地形顶点和法线；只在 terrain 变化时更新。
- `src/vk_engine.cpp:965-972` 每帧 flush 整个 particle allocation；只刷新活跃区间。
- 当前 `geometryTimeMs` 只测 CPU 录制命令时间，不能称为 GPU time；GPU 计时需 timestamp query。
- 增加 `gentle / balanced / aggressive` 参数预设、seed、输入来源显示、配置保存和 CSV/heightmap 导出。
- 当前只有 Windows/VS2022 x64 preset；README 应记录 CMake、编译器、Vulkan SDK、GPU/驱动以及六个 vendored 依赖的版本或 commit，并提供第三方归属清单。
- 当前工作区无法证明版本控制过程。若真实历史在别处，应恢复/提供；若确实不存在，应立即建立新的真实基线并从现在起小步提交，绝不能补造旧历史。

## 7. 最小验证与 benchmark 方案

### 7.1 正确性测试

至少自动化以下案例：

1. 平面：高度与梯度有解析值，水滴方向应一致。
2. 平地：不应产生侵蚀或质量变化。
3. 斜坡：应向下降方向移动；总质量误差低于预先声明的容差。
4. 盆地/局部最低点：应停止并沉积，不出现 NaN 或负水量。
5. 边界流出：携带 sediment 必须计入 outflow。
6. 运行中降低 max droplets：质量仍守恒。
7. 相同 seed 重置两次：最终高度图 hash/误差一致。
8. 10x0.1 s 与 60x1/60 s：在容差内得到相同结果。
9. PGM：P2、P5 8-bit、P5 16-bit、CRLF、注释和截断输入。
10. 参数极值：零侵蚀、零沉积、高蒸发、大半径，无崩溃/NaN。

### 7.2 性能实验

最低可交付矩阵：

- 地形：128x128、256x256、512x512。
- 活跃/总水滴：至少三个规模，例如 128、1024、4096。
- 固定相同 seed、初始高度图、模拟步数和参数。
- Release build，先预热，再重复多次；报告 median，并给离散程度或 p95。
- CPU：只计 erosion update，报告 ms/step 和 droplets/s。
- GPU：用 Vulkan timestamp query，避免把 UI、present 或 CPU command recording 混入。
- 正确性：同时记录 mass error、总侵蚀/沉积、CPU/GPU 最终高度图 RMSE/最大误差。
- 保存原始 CSV、硬件/驱动/Vulkan SDK/编译器版本和运行命令。

推荐结果图：运行时间/吞吐量曲线、CPU/GPU speedup、质量误差曲线、侵蚀前后高度差热图、代表性横截面。每张图都应回答一个 research question，而不是只做视觉展示。

## 8. 报告写作建议（按得分影响排序）

1. **Background research（30%）先写，不要留到最后。** 说明 problem context、现有方案、droplet 模型、GPU 并行冲突处理和 Vulkan compute 的取舍；使用系统化检索/筛选方法，并批判性比较，而不是逐篇摘要。
2. **Methodology（20%）建立“需求 -> 设计选择 -> 实现 -> 验证指标”的链。** 加架构/数据流图、参数公式表、风险和项目管理回顾。解释简化模型，例如平地或轻微上坡立即结束水滴（`src/terrain_erosion.cpp:284-286`）的原因及后果。
3. **Implementation and validation（20%）只写关键难点。** 重点是数据表示、同步、质量守恒、确定性和 CPU/GPU 等价性；避免把大量普通 Vulkan 初始化代码当作主要贡献。
4. **Results and discussion（20%）必须定量。** 将每个结果明确对应 aim/RQ；解释异常、有效性威胁、硬件依赖和不能推广的结论。
5. **Presentation（10%）准备可复现附录。** 包括构建/运行说明、完整参数、测试表、额外图表和原始数据位置。统一图号、表号、单位和引用格式。
6. **法律/社会/伦理/专业问题。** 至少讨论 heightmap 数据来源和许可、vendored 第三方库归属、实验可复现性、结果不应被误述为真实地貌预测，以及 CPU/GPU 能耗与硬件可访问性；不相关的方面也要解释为什么不相关。

建议章节结构：Introduction；Background and Related Work；Requirements and Methodology；System Design；Implementation；Validation and Experimental Method；Results；Discussion and Limitations；Conclusion and Future Work；References；Appendices。

## 9. 2026-08-11 至 2026-08-28 的恢复计划

| 日期 | 必须交付的成果 |
|---|---|
| Aug 11-12 | 决定 GPU/收窄范围；修复质量丢失和 present bug；确定动态缓冲同步方案；恢复或建立真实 Git 基线；同时完成论文 outline 和 research questions |
| Aug 13-15 | 扩展正确性测试；修复帧分块和 RNG reset；加入独立 CPU 计时、配置/seed 记录和 CSV 输出 |
| Aug 12-18 | 若 GPU 是核心目标，完成最小可验证 compute 路径；若收窄范围，则把时间投入更深入 CPU 验证和复杂度/可扩展性研究 |
| Aug 16-20 | 运行冻结版本的正式实验，保存原始数据；生成性能、误差和 before/after 图 |
| Aug 11-21（并行） | 完成 Introduction、Related Work、Methodology、Architecture 和 Implementation，不等实验结束才开始写 |
| Aug 21-24 | 写 Results、Discussion、Limitations、Conclusion 和 Future Work；逐项回答 RQ |
| Aug 25-26 | README、复现附录、第三方归属、图表/表格/引用统一 |
| Aug 27-28 | 冻结代码和数据；全文校对、长度/结构检查、干净环境复现、最终提交 |

## 10. 提交前 Definition of Done

- 项目可从 README 在干净环境中构建，shader 一定随源码重新编译。
- Debug 和 Release 测试均通过，且不存在 Vulkan validation error。
- 固定 seed 可复现；reset 可复现；不同帧分块在声明容差内一致。
- 所有结束路径和 UI 控制路径保持质量记账；报告给出绝对及相对 mass error。
- 若保留 GPU 目标，CPU/GPU 使用同一 workload，且同时报告速度和数值差异。
- 原始 CSV、参数、硬件/软件版本、运行命令和绘图方法均可追溯。
- 所有图表在正文中被解释；所有结论都由数据支持；限制和未来工作具体。
- 版本控制、项目计划、风险和设计选择有真实证据，不补造历史。
- 英文正文经过术语、语法、段落衔接和引用格式检查。

## 11. 最终优先级结论

如果时间有限，按以下顺序投入：

1. 修复正确性和同步问题，冻结一个可信版本。
2. 立即决定 GPU 实现还是正式收窄项目目标。
3. 建立自动化验证与可复现实验数据。
4. 优先写占 30% 的背景研究和占 20% 的结果/讨论。
5. 最后再做参数 presets、调试可视化和界面美化。

目前最有价值的优势是“已有可运行核心，可以很快转化为实验平台”；最大的风险是“把可运行演示误当成已经完成验证的研究成果”。只要接下来把范围、正确性、实验和论文证据连成闭环，项目仍有机会从基本原型提升到扎实的 MSc 提交。
