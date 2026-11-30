find_package(Qt6 REQUIRED COMPONENTS Test)

function(add_orbi_test name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE openorbital_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_orbi_test(test_selectors test_selectors.cpp)
add_orbi_test(test_pacer_cooldown test_pacer_cooldown.cpp)
add_orbi_test(test_exporter test_exporter.cpp)
add_orbi_test(test_post_list_model test_post_list_model.cpp)

add_executable(test_network_flows test_network_flows.cpp MockNetwork.h)
target_link_libraries(test_network_flows PRIVATE openorbital_core Qt6::Test)
add_test(NAME test_network_flows COMMAND test_network_flows)

