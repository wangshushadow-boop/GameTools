add_executable(inventory_transfer_test ../modules/inventory/tests/transfer_test.cpp)
target_link_libraries(inventory_transfer_test PRIVATE GameTools::GameTools)
add_test(NAME inventory.transfer COMMAND inventory_transfer_test)
