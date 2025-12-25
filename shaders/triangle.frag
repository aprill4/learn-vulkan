/**
 * 片段着色器 - 三角形
 *
 * 接收顶点着色器插值后的颜色，输出到屏幕
 */

#version 450

// ===== 从顶点着色器接收 =====
layout(location = 0) in vec3 fragColor;

// ===== 输出到颜色附件 =====
layout(location = 0) out vec4 outColor;

// ===== 主函数 =====
void main() {
    // fragColor 是顶点着色器传来的颜色，已经被 GPU 自动插值
    // 三角形内部的像素会得到三个顶点颜色的混合
    outColor = vec4(fragColor, 1.0);  // RGB + Alpha=1.0（不透明）
}

