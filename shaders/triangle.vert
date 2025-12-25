/**
 * 顶点着色器 - 三角形
 *
 * 这是最简单的顶点着色器：
 * - 顶点位置直接硬编码（不需要顶点缓冲区）
 * - 颜色也硬编码，传给片段着色器
 */

#version 450

// ===== 输出到片段着色器 =====
layout(location = 0) out vec3 fragColor;

// ===== 硬编码的顶点数据 =====
// 三角形的 3 个顶点位置（NDC 坐标：-1 到 1）
vec2 positions[3] = vec2[](
    vec2( 0.0, -0.5),  // 顶部
    vec2( 0.5,  0.5),  // 右下
    vec2(-0.5,  0.5)   // 左下
);

// 三角形的 3 个顶点颜色（RGB）
vec3 colors[3] = vec3[](
    vec3(1.0, 0.0, 0.0),  // 红色
    vec3(0.0, 1.0, 0.0),  // 绿色
    vec3(0.0, 0.0, 1.0)   // 蓝色
);

// ===== 主函数 =====
void main() {
    // gl_VertexIndex: 当前顶点的索引 (0, 1, 2)
    // gl_Position: 输出的裁剪空间位置 (vec4)

    // 设置顶点位置
    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);
    
    // 传递颜色给片段着色器
    fragColor = colors[gl_VertexIndex];
}

