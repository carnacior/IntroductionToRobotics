cmake_minimum_required(VERSION 3.16.0)
set(PROJECT_VER "1.0")

# LINIA NOUĂ - îi spune ESP-IDF să caute componente în folderul "src"
set(EXTRA_COMPONENT_DIRS "src") 

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(Lab5_ESP_IDF)