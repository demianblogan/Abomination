// What every pass of FSR 3 (AMD FidelityFX Super Resolution 3.1.6, see Renderer::Fsr3) in this game includes first: the
// language and the options its headers are compiled with. Each pass then names its bindings and includes the headers of
// the FidelityFX folder (see ffx_fsr3upscaler_callbacks_gl.h for what was changed for OpenGL).

// The headers are written for several languages and for the CPU; this is the GPU in GLSL.
#define FFX_GPU 1
#define FFX_GLSL 1

// No 16-bit math (GL_EXT_shader_16bit_storage is a Vulkan extension) and no wave (subgroup) operations: the plain 32-bit
// paths of the headers, which every OpenGL 4.6 driver compiles. FFX_SKIP_EXT leaves out their Vulkan #extension lines.
#define FFX_HALF 0
#define FFX_SKIP_EXT 1
#define FFX_SPD_NO_WAVE_OPERATIONS 1

// The colour FSR gets is the scene before eye adaptation and tone mapping: values above 1 (HDR).
#define FFX_FSR3UPSCALER_OPTION_HDR_COLOR_INPUT 1
// The motion of every pixel is at the size the scene is drawn at (the render size), not the size of the screen.
#define FFX_FSR3UPSCALER_OPTION_LOW_RESOLUTION_MOTION_VECTORS 1
// That motion does not include the jitter (the sub-pixel shift of the camera every frame).
#define FFX_FSR3UPSCALER_OPTION_JITTERED_MOTION_VECTORS 0
// Depth as OpenGL writes it: 0 at the near plane, 1 at the far one (not reversed).
#define FFX_FSR3UPSCALER_OPTION_INVERTED_DEPTH 0
