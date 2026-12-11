cmake_minimum_required(VERSION 3.22.1)
project(techde_vm_bridge C)

add_library(techde-vm SHARED qemu_bridge.c)
find_library(log-lib log)
target_link_libraries(techde-vm ${log-lib} dl)
