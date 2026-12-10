# Copyright 2026 Maxim Pavlov (MaxEELabs)
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0

# MPLAB for VS Code and MPLAB CLI load this file after generation.
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/../board-led.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../usb-cdc.cmake")

set(firmware_target PICnUSB_default_default_XC8_compile)
set(project_root "${CMAKE_CURRENT_LIST_DIR}/../../..")
target_link_libraries(${firmware_target} PRIVATE PIC16RGB::ws2812)
picnusb_enable_cdc(${firmware_target})
target_include_directories(${firmware_target} PRIVATE
    "${project_root}/src/board"
    "${project_root}/examples/cdc-sense/app"
    "${project_root}/examples/cdc-sense/sense")
