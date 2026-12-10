set(NAME pac.verifier.dim_ucc_pac_verifier)
desbordante_add_lib(NAME)
target_sources(${NAME} PRIVATE dim_ucc_pac_verifier.cpp histogram_ucc_pac_verifier_base.cpp)
target_link_libraries(
    ${NAME}
    PUBLIC ${DESBORDANTE_PREFIX}::config ${DESBORDANTE_PREFIX}::model::types
           ${DESBORDANTE_PREFIX}::pac ${DESBORDANTE_PREFIX}::pac::model
           ${DESBORDANTE_PREFIX}::pac::verifier
    PRIVATE ${DESBORDANTE_PREFIX}::util magic_enum::magic_enum ${DESBORDANTE_PREFIX}::model::table
            spdlog::spdlog_header_only
)
