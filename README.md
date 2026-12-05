# 基于 HSV 色域的红蓝目标视频检测
[关键帧结果](result/keyframe_result.jpg)
## 1. 提交内容

```text
├── CMakeLists.txt
├── README.md
├── src/
│   ├── main.cpp                         # 统一入口
│   ├── app/color_mask_demo.{h,cpp}      # 命令行解析、配置构造、错误码
│   ├── app/video_annotator.{h,cpp}      # 视频处理流水线、绘制、统计
│   ├── algorithm/color_segmenter.{h,cpp}
│   ├── algorithm/contour_extractor.{h,cpp}
│   ├── config/detection_config.h
│   ├── model/detection_types.h
│   └── util/output_utils.{h,cpp}
└── result/
    ├── red_blue_annotated.mp4     # 完整标注视频
    ├── red_mask_sample.png        # 75% 帧红色掩码
    ├── blue_mask_sample.png       # 75% 帧蓝色掩码
    ├── keyframe_result.jpg        # 75% 帧标注图
    └── run_summary.txt            # 本次运行的参数、帧数、检测统计与输出路径
```

## 2. 开发与编译环境

- Ubuntu 22.04 LTS
- C++17
- CMake 
- OpenCV（`libopencv-dev`，含 `core`、`imgproc`、`imgcodecs`、`videoio`）

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel "$(nproc)"
```

生成可执行文件：`build/color_mask_demo`。

## 3. 运行

```bash
mkdir -p input
#将 视频文件 放入 input/
./build/color_mask_demo input/视频文件 result
```

参数：

| 参数 | 说明 |
| --- | --- |
| 第 1 个 | 输入 MP4 路径 |
| 第 2 个 | 输出目录；不存在时自动创建，已存在时覆盖同名结果 |

## 4. 处理流程
|要求| 实现位置 | 说明 |
| --- | --- | --- |
| 1. `VideoCapture` 按时间顺序读取全部帧 | `app/video_annotator.cpp` | `while (capture.read(frame))` 顺序读取，不跳帧；统计实际读取帧数 |
| 2. `cvtColor` BGR → HSV | `algorithm/color_segmenter.cpp` | 每帧只转换一次，红蓝共用 |
| 3. `inRange` 生成红/蓝掩码 | `algorithm/color_segmenter.cpp` | 红色两段、蓝色一段，S/V 下限统一 |
| 4. 红色双区间 + `bitwise_or` | `algorithm/color_segmenter.cpp` | H[0,10] 与 H[170,180] 分别 `inRange` 后合并 |
| 5. `findContours` | `algorithm/contour_extractor.cpp` | `RETR_EXTERNAL` + `CHAIN_APPROX_SIMPLE` |
| 6. `contourArea` 过滤小面积噪声 | `algorithm/contour_extractor.cpp` | 阈值集中在 `config/detection_config.h`，默认 5000 px |
| 7. `boundingRect` + `rectangle` | `algorithm/contour_extractor.cpp` / `app/video_annotator.cpp` | 红目标红框、蓝目标蓝框，颜色严格对应 |
| 8. `VideoWriter` 输出完整视频 | `app/video_annotator.cpp` | 输出帧率取输入 `CAP_PROP_FPS`，尺寸取首帧，逐帧校验一致 |
| 9. 失败与边界提示 | `app/color_mask_demo.cpp` / `app/video_annotator.cpp` | 参数错误、输入打开、输出创建、提前结束、无目标均有明确终端提示 |

参数解析、配置构造和返回码集中在 `app/color_mask_demo.cpp`，具体视频处理由 `app/video_annotator.cpp` 完成。

同一方块的相邻面可能被深色棱线或白色贴纸切成多个轮廓。程序在 `findContours` 之后，对同色、间距不超过 12 px 的外接矩形做合并，再绘制，避免同一个方块出现多个重叠框。合并只发生在同色掩码内部，红蓝不会互相合并。

## 5. 参数与调节依据

所有参数集中在 `src/config/detection_config.h`，方便更改。

| 参数 | 取值 | 调节依据 |
| --- | --- | --- |
| 红色 H | `[0,10] ∪ [170,180]` | 红色跨过 OpenCV 色环 0/180；实测红方块正面 H≈179、侧面 H≈0–5，必须双区间覆盖 |
| 红色 S/V 下限 | `S≥120, V≥45` | 木地板 S 通常 10–80，白色贴纸 S<60；S≥120 可排除二者，V≥45 保留暗部 |
| 蓝色 H | `[110,135]` | 蓝方块实测 H 集中在 108–122；下限 110 可排除浅蓝篷布（H≈104–107）等背景蓝色物体 |
| 蓝色 S/V 下限 | `S≥120, V≥40` | 排除白字、灰白地面和反光；V≥40 保留深蓝侧面 |
| 最小轮廓面积 | `5000 px` | 约 1920×1080 的 0.24%，相当于 70×70 区域；实测目标框面积约 1.8 万–59 万 px，噪声/反光碎片多在 5000 以下 |
| 开运算 | 5×5 椭圆核 | 去掉孤立噪点和小块反光 |
| 闭运算 | 7×7 椭圆核 | 填补高光造成的小孔，不改变大轮廓 |
| 相邻框合并间距 | 12 px | 同一方块面与面之间的缝隙通常 <12 px；不同方块间距通常 >100 px，不会被误合并 |
| 样例帧 | 75% | 该帧红蓝方块均完整可见，掩码和标注图最清晰 |

> 蓝色 S 下限没有取更低值：白色贴纸在蓝色反光下会短暂偏蓝，`S≥120` 与面积门限共同抑制这类小块；代价是极暗的蓝色边缘可能少几个像素，但不影响外接矩形。

## 6. 结果与统计

输入：`视频文件`
| 指标 | 红色 | 蓝色 |
| --- | --- | --- |
| 检出帧数 | 356 / 356（100%） | 332 / 356（93.3%） |
| 总框数 | 512 | 449 |
| 单帧最多框数 | 3 | 3 |
| 平均框数/帧 | 1.44 | 1.26 |
| 缺失帧段（0-based） | 无 | 136–159（第 137–160 帧，约 4.53–5.30 s） |
| 无任何目标的帧 | 0 | 0 |

蓝色缺失的 24 帧是摄像机贴近红色方块、蓝色方块完全移出画面的区间。程序在这些帧不绘制蓝框，HUD 显示 `BLUE 0`，不会把红色误标成蓝色；蓝色重新进入画面后立即恢复检测。

## 7. 稳定性与误差分析

- **移动与旋转**：逐帧独立检测，不依赖上一帧位置；方块旋转时外接矩形跟随当前可见轮廓，不会累积漂移。相邻面被棱线切开时由 12 px 合并规则合成一个框。
- **光照与阴影**：HSV 的 H/S 对亮度变化不敏感；S≥120 把低饱和木纹、白线、白色贴纸排除；V 下限保留暗部。强反光会造成少量孔洞，闭运算可填补。
- **背景干扰**：木地板为橙黄色且低饱和，白线/贴纸为低饱和，均不进入红/蓝掩码；浅蓝篷布等背景蓝色物体通过 H≥110 排除。
- **目标遮挡/出画**：蓝方块出画期间不产生框，也不进行跨帧保持，因此不会出现“框留在原地”的假跟随；重新入画后由当前帧重新检测。
- **同色目标粘连**：若两个同色方块在画面中紧贴且间距小于 12 px，可能被合并成一个大框。5% 附近前景蓝方块与背景蓝方块在画面上相邻，连通域被合并为一个蓝框；其余时间两者分开。红蓝异色始终独立处理，不会互相合并。
- **面积门限的取舍**：小于 5000 px 的边缘碎片会被丢弃，例如首帧背景蓝色方块只露出一小条时不会出框；这是为抑制噪声做的保守取舍。
