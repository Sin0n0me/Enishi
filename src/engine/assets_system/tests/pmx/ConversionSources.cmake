include_guard(GLOBAL)

function(enishi_add_pmx_conversion_sources target)
    set(pmx "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../../src/assets_system/model/model_loader/pmx")
    target_sources(${target} PRIVATE
        "${pmx}/pmx_validation.cpp"
        "${pmx}/pmx_runtime_support.cpp"
        "${pmx}/conversion/materials.cpp"
        "${pmx}/conversion/physics.cpp"
        "${pmx}/pmx_to_model_data.cpp")
endfunction()
