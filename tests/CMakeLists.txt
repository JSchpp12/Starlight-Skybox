find_package(GTest CONFIG REQUIRED)

add_executable(starlight_skybox_tests
    test_SkyboxLibraryReader.cpp
)

target_link_libraries(starlight_skybox_tests PRIVATE
    starlight_skybox
    GTest::gtest
    GTest::gtest_main
)

target_compile_features(starlight_skybox_tests PRIVATE cxx_std_23)

include(GoogleTest)
gtest_discover_tests(starlight_skybox_tests)
