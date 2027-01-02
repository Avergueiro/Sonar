# Finding Qt's CMake metadata does not prove that its C++ ABI matches MSVC.
if(WIN32)
 include(CheckCXXSourceCompiles)
 include(CMakePushCheckState)
 cmake_push_check_state(RESET)
 set(CMAKE_REQUIRED_LIBRARIES Qt6::Core)
 if(MSVC)
  set(CMAKE_REQUIRED_FLAGS "/Zc:__cplusplus")
 endif()
 # Recheck after the developer changes Qt/toolchain in an existing build tree.
 unset(SONAR_QT_CORE_LINKS CACHE)
 check_cxx_source_compiles("#include <QCoreApplication>
 int main(int argc, char **argv) { QCoreApplication app(argc, argv); return 0; }"
 SONAR_QT_CORE_LINKS)
 cmake_pop_check_state()
 if(NOT SONAR_QT_CORE_LINKS)
  message(FATAL_ERROR
   "Qt Core cannot link with the selected C++ compiler. Qt6_DIR=${Qt6_DIR}. "
   "Use a Windows x64 Qt SDK built for the same C++ ABI (MSVC Qt with MSVC, "
   "MinGW Qt with MinGW). Finding Qt6Config.cmake alone is insufficient. "
   "See CMakeFiles/CMakeConfigureLog.yaml for the compile/link error.")
 endif()
endif()
