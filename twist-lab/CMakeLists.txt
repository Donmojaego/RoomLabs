cmake_minimum_required(VERSION 3.22)
project(TwistLab VERSION 0.1.0 LANGUAGES C CXX)
set(PRODUCT_LABEL "Twist Lab")
set(PRODUCT_ID com.roomlabsaudio.twistlab)
set(PRODUCT_CODE TwLb)
set(EXTRA_ART art/storm_sky.png art/storm_terrain.png art/storm_vortex.png art/storm_gravure.png
  art/vortex_chamber.png art/vortex_plasma.png
  art/knob_a_base.png art/knob_a_needle.png art/knob_b_base.png art/knob_b_needle.png art/knob_c_base.png art/knob_c_needle.png
  art/tab_a_off.png art/tab_a_on.png art/tab_b_off.png art/tab_b_on.png art/tab_c_off.png art/tab_c_on.png
  art/bypass_a_off.png art/bypass_a_on.png art/bypass_b_off.png art/bypass_b_on.png art/bypass_c_off.png art/bypass_c_on.png)
include(../common/faceplate/Faceplate.cmake)
if(TARGET ${PROJECT_NAME})
  target_compile_definitions(${PROJECT_NAME} PRIVATE RL_TWIST_CURVES=1)
endif()
