// mandelbulb.c
// Standalone C application for rendering a rotating 3D Mandelbulb using ray marching in GLSL.
// Uses SDL2 for window/input, GLEW for OpenGL extensions, OpenGL for rendering.

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <GL/glew.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define WINDOW_WIDTH 800
#define WINDOW_HEIGHT 600
#define MAX_STEPS 256
#define MIN_DIST 0.001f
#define MAX_DIST 100.0f

// Vertex shader source
static const char *vertex_shader_source = R"(
#version 330 core
layout (location = 0) in vec2 aPos;
void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

// Fragment shader source (embedded for standalone)
static const char *fragment_shader_source = R"(
#version 330 core
out vec4 FragColor;
uniform vec2 u_resolution;
uniform float u_time;

// HSV to RGB conversion
vec3 hsv2rgb(vec3 c) {
    vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

// Rotation matrix around Y-axis
mat3 rotateY(float angle) {
    float c = cos(angle);
    float s = sin(angle);
    return mat3(
        c, 0.0, s,
        0.0, 1.0, 0.0,
        -s, 0.0, c
    );
}

// Mandelbulb distance estimator (power-8)
// Returns vec2(de_distance, iterations)
vec2 mandelbulbDE(vec3 pos, float angle) {
    vec3 p = rotateY(angle) * pos;  // Rotate the position for animation
    vec3 z = p;
    float dr = 1.0;
    float r = 0.0;
    int iterations = 0;
    const int maxIter = 8;  // Fixed iterations for DE approximation
    const float bailout = 4.0;
    
    for (int i = 0; i < maxIter; i++) {
        r = length(z);
        if (r > bailout) break;
        
        // Convert to polar coordinates
        float theta = acos(z.z / r) * 8.0;  // Power 8
        float phi = atan(z.y, z.x) * 8.0;
        dr = pow(r, 7.0) * 8.0 * dr + 1.0;  // Derivative for DE
        
        // Scale and convert back to cartesian
        float zr = pow(r, 8.0);
        z = zr * vec3(sin(theta) * cos(phi), sin(theta) * sin(phi), cos(theta));
        z += p;  // Add original position
        
        iterations++;
    }
    
    float de = 0.5 * log(r) * r / dr;
    return vec2(de, float(iterations));
}

// Ray marching loop
float rayMarch(vec3 ro, vec3 rd, float time) {
    float totalDist = 0.0;
    for (int i = 0; i < 256; i++) {  // Max steps for efficiency
        vec3 p = ro + rd * totalDist;
    vec2 res = mandelbulbDE(p, time);
    float dist = res.x;
    if (dist < 0.001) break;  // Hit surface
    totalDist += dist;
    if (totalDist > 100.0) break;  // Too far
    }
    return totalDist;
}

// Finite difference normal calculation
vec3 calcNormal(vec3 pos, float time) {
    const float eps = 0.001;
    vec2 res = mandelbulbDE(pos, time);
    vec3 n;
    n.x = mandelbulbDE(pos + vec3(eps, 0, 0), time).x - res.x;
    n.y = mandelbulbDE(pos + vec3(0, eps, 0), time).x - res.x;
    n.z = mandelbulbDE(pos + vec3(0, 0, eps), time).x - res.x;
    return normalize(n);
}

// Simple Lambertian lighting
float diffuseLighting(vec3 normal, vec3 lightDir) {
    return max(dot(normal, lightDir), 0.0);
}

void main() {
    vec2 uv = (gl_FragCoord.xy - 0.5 * u_resolution.xy) / u_resolution.y;  // Aspect-corrected UV
    vec3 ro = vec3(0.0, 0.0, 3.0);  // Camera position
    vec3 rd = normalize(vec3(uv, -1.0));  // Ray direction (perspective)
    
    float t = rayMarch(ro, rd, u_time);
    vec3 color = vec3(0.0);  // Black background
    
    if (t < 100.0) {
        vec3 p = ro + rd * t;  // Hit point
        vec2 res = mandelbulbDE(p, u_time);
        float iterations = res.y;
        
        // Calculate normal for lighting
        vec3 normal = calcNormal(p, u_time);
        vec3 lightDir = normalize(vec3(1.0, 1.0, 1.0));  // Fixed light
        float diff = diffuseLighting(normal, lightDir);
        
        // Dynamic coloring: HSV hue based on time and iterations
        float hue = mod(u_time * 0.1 + iterations * 0.1, 1.0);
        vec3 hsv = vec3(hue, 0.8, 0.5 + 0.5 * sin(u_time * 0.5));  // Vary saturation/value with time
        vec3 baseColor = hsv2rgb(hsv);
        
        // Apply lighting
        color = baseColor * (0.2 + 0.8 * diff);  // Ambient + diffuse
    }
    
    FragColor = vec4(color, 1.0);
}
)";

int main(int argc, char *argv[]) {
    // Initialize SDL
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL init failed: %s\n", SDL_GetError());
        return 1;
    }
    
    // Create window
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    
    SDL_Window *window = SDL_CreateWindow("Mandelbulb Ray Marching",
                                          SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          WINDOW_WIDTH, WINDOW_HEIGHT,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
    if (!window) {
        fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    
    // Create OpenGL context
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (!context) {
        fprintf(stderr, "GL context creation failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    
    // Initialize GLEW
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        fprintf(stderr, "GLEW init failed\n");
        SDL_GL_DeleteContext(context);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // Ensure the viewport matches the window size
    glViewport(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT);
    
    // Compile shaders
    GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertex_shader_source, NULL);
    glCompileShader(vertexShader);
    
    // Check vertex shader compilation
    GLint success;
    glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(vertexShader, 512, NULL, infoLog);
        fprintf(stderr, "Vertex shader compilation failed: %s\n", infoLog);
    }
    
    GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragment_shader_source, NULL);
    glCompileShader(fragmentShader);
    
    // Check fragment shader compilation
    glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(fragmentShader, 512, NULL, infoLog);
        fprintf(stderr, "Fragment shader compilation failed: %s\n", infoLog);
    }
    
    // Link program
    GLuint shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);
    
    // Check linking
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog);
        fprintf(stderr, "Shader program linking failed: %s\n", infoLog);
    }
    
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    
    // Quad vertices (full screen)
    float vertices[] = {
        -1.0f, -1.0f,
         1.0f, -1.0f,
        -1.0f,  1.0f,
         1.0f,  1.0f
    };
    
    // VAO/VBO setup
    GLuint VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    // Enable depth test (though not strictly needed for raymarch)
    glEnable(GL_DEPTH_TEST);
    
    // Get uniform locations
    GLint timeLoc = glGetUniformLocation(shaderProgram, "u_time");
    GLint resLoc = glGetUniformLocation(shaderProgram, "u_resolution");
    
    // Main loop
    int quit = 0;
    Uint32 lastTime = SDL_GetTicks();
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                quit = 1;
            }
        }
        
        // Clear screen
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        
        // Use shader
        glUseProgram(shaderProgram);
        
        // Update time uniform
        float currentTime = (SDL_GetTicks() - lastTime) / 1000.0f;
        glUniform1f(timeLoc, currentTime);
        
        // Set resolution
        glUniform2f(resLoc, (float)WINDOW_WIDTH, (float)WINDOW_HEIGHT);
        
        // Draw quad (two triangles)
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        
        // Swap buffers
        SDL_GL_SwapWindow(window);
        
        // Cap FPS (optional, for smoothness)
        SDL_Delay(16);  // ~60 FPS
    }
    
    // Cleanup
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteProgram(shaderProgram);
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    
    return 0;
}