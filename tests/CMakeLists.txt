# 详细用例链接单模块库，最小调用示例检查聚合库中确实包含该模块。
function(gametools_test name source library)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE GameTools::${library})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

if(TARGET GameTools::Inventory)
    gametools_test(inventory.transfer ../modules/inventory/tests/transfer_test.cpp Inventory)
    gametools_test(aggregate.transfer ../examples/transfer.cpp GameTools)
endif()

if(TARGET GameTools::Math)
    gametools_test(math.space ../modules/math/tests/space_test.cpp Math)
    gametools_precise_math(math.space)
    gametools_test(math.spiral ../modules/math/tests/spiral_test.cpp Math)
    gametools_precise_math(math.spiral)
    gametools_test(aggregate.rotate ../examples/rotate.cpp GameTools)
endif()
