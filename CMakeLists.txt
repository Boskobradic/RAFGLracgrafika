cmake_minimum_required(VERSION 3.10)
project(RAFGL)

set(CMAKE_C_STANDARD 11)

# Include directories - simplified
include_directories(
        RAFGL/include
        RAFGL/include/glad
        RAFGL/include/KHR
        RAFGL/glfw-3.4.bin.WIN64/include
)

# Find and link GLFW library
# Add the GLFW library directory
link_directories(RAFGL/libs/glfw)

# Add your source files (NOT header files!)
add_executable(RAFGL
        RAFGL/src/glad/glad.c
        RAFGL/src/main_state.c
        RAFGL/main.c
)

# Link the required libraries
target_link_libraries(RAFGL
        glfw3  # Link against GLFW
        opengl32  # OpenGL library
        gdi32  # Windows GDI
        user32  # Windows user functions
        kernel32  # Windows kernel functions
)

# Copy DLL to output directory (if using dynamic linking)
add_custom_command(TARGET RAFGL POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/RAFGL/libs/glfw/glfw3.dll"
        $<TARGET_FILE_DIR:RAFGL>
)