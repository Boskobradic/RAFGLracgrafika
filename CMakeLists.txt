cmake_minimum_required(VERSION 3.10)
project(RG25D1_BoskoBradicRN6223)

set(CMAKE_C_STANDARD 11)


include_directories(
        RG25D1_BoskoBradicRN6223/include
        RG25D1_BoskoBradicRN6223/include/glad
        RG25D1_BoskoBradicRN6223/include/KHR
        RG25D1_BoskoBradicRN6223/glfw-3.4.bin.WIN64/include
)


link_directories(RG25D1_BoskoBradicRN6223/libs/glfw)


add_executable(RG25D1_BoskoBradicRN6223
        RG25D1_BoskoBradicRN6223/src/glad/glad.c
        RG25D1_BoskoBradicRN6223/src/main_state.c
        RG25D1_BoskoBradicRN6223/main.c
)


target_link_libraries(RG25D1_BoskoBradicRN6223
        glfw3
        opengl32
        gdi32
        user32
        kernel32
)


add_custom_command(TARGET RG25D1_BoskoBradicRN6223 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/RG25D1_BoskoBradicRN6223/libs/glfw/glfw3.dll"
        $<TARGET_FILE_DIR:RG25D1_BoskoBradicRN6223>
)