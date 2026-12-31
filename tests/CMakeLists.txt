# 详细用例链接单模块库，最小调用示例检查聚合库中确实包含该模块。
function(gametools_test name source library)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE GameTools::${library})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

function(gametools_register_example name source)
    gametools_test(aggregate.${name} "${source}" GameTools)
endfunction()

include(../examples/Examples.cmake)

# 常规用例名与 tests 目录下的文件名对应，逐模块显式列出。
function(gametools_module_tests module)
    if(NOT TARGET GameTools::${module})
        return()
    endif()
    string(TOLOWER "${module}" folder)
    foreach(case IN LISTS ARGN)
        gametools_test(${folder}.${case} ../modules/${folder}/tests/${case}_test.cpp ${module})
    endforeach()
endfunction()

if(TARGET GameTools::Action)
    gametools_test(action.core ../modules/action/tests/action_test.cpp Action)
endif()
gametools_module_tests(Action combo interaction progress)

gametools_module_tests(Crafting recipe order)
gametools_module_tests(Attributes value)
gametools_module_tests(Equipment loadout)
gametools_module_tests(Combat strike heal contact hit_window periodic magazine draw contribution target)
if(TARGET GameTools::Combat)
    set_tests_properties(aggregate.combat_preview PROPERTIES PASS_REGULAR_EXPRESSION "outcome=Blocked reaction=None damage=45 absorbed=30 applied=15")
    add_test(NAME combat.preview_parry COMMAND aggregate.combat_preview parry_ms=91)
    set_tests_properties(combat.preview_parry PROPERTIES PASS_REGULAR_EXPRESSION "outcome=Parried reaction=None damage=0")
    add_test(NAME combat.preview_break COMMAND aggregate.combat_preview stamina=9)
    set_tests_properties(combat.preview_break PROPERTIES PASS_REGULAR_EXPRESSION "outcome=GuardBroken reaction=Down")
    add_test(NAME combat.preview_miss COMMAND aggregate.combat_preview end_ms=130)
    set_tests_properties(combat.preview_miss PROPERTIES PASS_REGULAR_EXPRESSION "outcome=Miss")
    add_test(NAME combat.preview_invalid COMMAND aggregate.combat_preview block_bp=10001)
    set_tests_properties(combat.preview_invalid PROPERTIES WILL_FAIL TRUE)
endif()

gametools_module_tests(Resource harvest)
gametools_module_tests(Skill eligibility grants)
gametools_module_tests(Quest progress)
gametools_module_tests(Economy trade)
gametools_module_tests(Loot draw)
gametools_module_tests(Inventory batch transfer slots clears)
gametools_module_tests(Math range space rotation spiral aabb_index geometry grid polygon obb spring)
gametools_module_tests(Planet sphere grid path sampling slope drainage)
gametools_module_tests(Terrain field path soil hydrology)
gametools_module_tests(Destruction support topology damage stability footprint load collapse solver)
gametools_module_tests(Building placement socket snap replacement batch stock pattern assembly rigid drag anchors poses projection)
gametools_module_tests(Voxel chunk demand edit components footprint cell_damage boxes)

foreach(name IN ITEMS math.space math.spiral math.aabb_index math.geometry math.grid math.polygon math.obb
                      planet.sphere planet.grid planet.path planet.sampling planet.slope planet.drainage
                      terrain.field terrain.path terrain.soil terrain.hydrology voxel.demand
                      destruction.footprint building.placement building.stock math.rotation math.spring
                      building.rigid building.drag building.anchors building.poses building.projection)
    if(TARGET ${name})
        gametools_precise_math(${name})
    endif()
endforeach()
