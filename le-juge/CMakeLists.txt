cmake_minimum_required(VERSION 3.22)
project(LeJuge VERSION 0.1.0 LANGUAGES C CXX)
set(PRODUCT_LABEL "Le Juge")
set(PRODUCT_ID com.roomlabsaudio.lejuge)
set(PRODUCT_CODE LeJg)
set(EXTRA_ART art/gavel_a.png art/gavel_b.png art/gavel_c.png
  art/block_a.png art/block_b.png art/block_c.png
  art/knob_a_base.png art/knob_a_needle.png
  art/knob_b_base.png art/knob_b_needle.png
  art/knob_c_base.png art/knob_c_needle.png
  art/bypass_a_off.png art/bypass_a_on.png
  art/bypass_b_off.png art/bypass_b_on.png
  art/bypass_c_off.png art/bypass_c_on.png)
include(../common/faceplate/Faceplate.cmake)
if(TARGET ${PROJECT_NAME})
  target_compile_definitions(${PROJECT_NAME} PRIVATE RL_JUDGE_FACE=1)
endif()
