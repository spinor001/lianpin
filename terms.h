#pragma once

namespace lianpin {
struct Term {
    const char *code;
    const char *text;
};

// Explicit syllables also allow libime to use these words inside sentences.
inline constexpr Term technical[] = {
    {"xie'dai'ma", "写代码"}, {"zhong'ying'wen'hun'shu", "中英文混输"},
    {"pin'yin'shu'ru'fa", "拼音输入法"}, {"ti'jiao'dai'ma", "提交代码"},
    {"zi'dong'jiu'cuo", "自动纠错"}, {"zi'dong'shi'bie", "自动识别"},
    {"lun'zu", "轮足"}, {"lun'zu'ji'qi'ren", "轮足机器人"},
    {"si'zu'ji'qi'ren", "四足机器人"}, {"ren'xing'ji'qi'ren", "人形机器人"},
    {"ji'qi'gou", "机器狗"}, {"ji'qi'ren'fang'zhen", "机器人仿真"},
    {"ji'qi'ren'kong'zhi", "机器人控制"}, {"ji'xie'bi", "机械臂"},
    {"ju'shen'zhi'neng", "具身智能"}, {"zi'you'du", "自由度"},
    {"fang'zhen", "仿真"}, {"fang'zhen'huan'jing", "仿真环境"},
    {"zuo'fang'zhen", "做仿真"}, {"jin'xing'fang'zhen", "进行仿真"},
    {"fang'zhen'mo'xing", "仿真模型"}, {"fang'zhen'ping'tai", "仿真平台"},
    {"fang'zhen'qi", "仿真器"}, {"wu'li'yin'qing", "物理引擎"},
    {"yun'dong'kong'zhi", "运动控制"}, {"yun'kong", "运控"},
    {"yun'dong'xue", "运动学"}, {"ni'yun'dong'xue", "逆运动学"},
    {"dong'li'xue", "动力学"}, {"ni'dong'li'xue", "逆动力学"},
    {"gui'ji'gui'hua", "轨迹规划"}, {"lu'jing'gui'hua", "路径规划"},
    {"bu'tai", "步态"}, {"bu'tai'gui'hua", "步态规划"},
    {"zu'duan", "足端"}, {"zu'duan'gui'ji", "足端轨迹"},
    {"guan'jie'jiao'du", "关节角度"}, {"guan'jie'li'ju", "关节力矩"},
    {"jiao'su'du", "角速度"}, {"jiao'jia'su'du", "角加速度"},
    {"xian'su'du", "线速度"}, {"li'ju", "力矩"}, {"niu'ju", "扭矩"},
    {"zu'ni", "阻尼"}, {"qian'kui'kong'zhi", "前馈控制"},
    {"mo'xing'yu'ce'kong'zhi", "模型预测控制"}, {"quan'shen'kong'zhi", "全身控制"},
    {"bi'huan'kong'zhi", "闭环控制"}, {"kong'zhi'qi", "控制器"},
    {"zi'tai'jie'suan", "姿态解算"}, {"si'yuan'shu", "四元数"},
    {"ou'la'jiao", "欧拉角"}, {"ya'ke'bi'ju'zhen", "雅可比矩阵"},
    {"guan'xing'ce'liang'dan'yuan", "惯性测量单元"}, {"ji'guang'lei'da", "激光雷达"},
    {"qiang'hua'xue'xi", "强化学习"}, {"shen'du'qiang'hua'xue'xi", "深度强化学习"},
    {"mo'fang'xue'xi", "模仿学习"}, {"ji'qi'xue'xi", "机器学习"},
    {"shen'du'xue'xi", "深度学习"}, {"shen'jing'wang'luo", "神经网络"},
    {"ce'lve'wang'luo", "策略网络"}, {"jia'zhi'wang'luo", "价值网络"},
    {"jiang'li'han'shu", "奖励函数"}, {"jiang'li'zhi", "奖励值"},
    {"sun'shi'han'shu", "损失函数"}, {"xue'xi'lv", "学习率"},
    {"guan'ce'liang", "观测量"}, {"dong'zuo'kong'jian", "动作空间"},
    {"yu'sui'ji'hua", "域随机化"}, {"ke'cheng'xue'xi", "课程学习"},
    {"xun'lian'qu'xian", "训练曲线"}, {"xun'lian'ri'zhi", "训练日志"},
    {"mo'xing'bu'shu", "模型部署"}, {"shi'ji'bu'shu", "实机部署"},
    {"shi'ji'ce'shi", "实机测试"}, {"chong'dian'dui'zhuang", "充电对桩"},
    {"zi'dong'chong'dian", "自动充电"}, {"hua'ti", "话题"},
    {"gong'zuo'kong'jian", "工作空间"}, {"gong'neng'bao", "功能包"},
    {"zuo'biao'xi", "坐标系"}, {"zhen'lv", "帧率"}, {"cai'yang'lv", "采样率"},
};

// These tokens can be embedded in Chinese input without switching modes.
inline constexpr Term latin[] = {
    {"windows", "Windows"}, {"windows10", "Windows 10"}, {"windows11", "Windows 11"},
    {"win10", "Win10"}, {"win11", "Win11"}, {"macos", "macOS"}, {"ios", "iOS"},
    {"android", "Android"}, {"microsoft", "Microsoft"}, {"wsl", "WSL"}, {"wsl2", "WSL2"},
    {"chatgpt", "ChatGPT"}, {"openai", "OpenAI"}, {"codex", "Codex"},
    {"copilot", "Copilot"}, {"wechat", "WeChat"}, {"google", "Google"},
    {"chrome", "Chrome"}, {"firefox", "Firefox"}, {"gitlab", "GitLab"},
    {"excel", "Excel"}, {"word", "Word"}, {"office", "Office"}, {"pdf", "PDF"},
    {"javascript", "JavaScript"}, {"typescript", "TypeScript"}, {"java", "Java"},
    {"matlab", "MATLAB"}, {"simulink", "Simulink"}, {"canbus", "CAN bus"},
    {"wifi", "WiFi"}, {"bluetooth", "Bluetooth"}, {"usb", "USB"},
    {"ros2", "ROS2"}, {"ros1", "ROS1"}, {"ros", "ROS"},
    {"mujoco", "MuJoCo"}, {"isaacgym", "Isaac Gym"}, {"isaacsim", "Isaac Sim"},
    {"isaaclab", "Isaac Lab"}, {"leggedgym", "legged_gym"}, {"rslrl", "rsl_rl"},
    {"cpp", "C++"}, {"c++", "C++"}, {"python", "Python"}, {"pytorch", "PyTorch"},
    {"tensorboard", "TensorBoard"}, {"tensorflow", "TensorFlow"},
    {"plotjuggler", "PlotJuggler"}, {"gazebo", "Gazebo"}, {"rviz2", "RViz2"},
    {"rviz", "RViz"}, {"urdf", "URDF"}, {"xacro", "Xacro"}, {"cuda", "CUDA"},
    {"ubuntu", "Ubuntu"}, {"linux", "Linux"}, {"cmake", "CMake"},
    {"vscode", "VS Code"}, {"github", "GitHub"}, {"git", "Git"},
    {"jetson", "Jetson"}, {"nvidia", "NVIDIA"}, {"opencv", "OpenCV"},
    {"docker", "Docker"}, {"sim2real", "Sim2Real"}, {"sim2sim", "Sim2Sim"},
    {"ppo", "PPO"}, {"mpc", "MPC"}, {"imu", "IMU"}, {"pid", "PID"},
    {"slam", "SLAM"}, {"gpu", "GPU"}, {"cpu", "CPU"}, {"ssh", "SSH"},
};
} // namespace lianpin
