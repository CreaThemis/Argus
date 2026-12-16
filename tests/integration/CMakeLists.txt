if(TARGET argus_cli)
    add_test(
        NAME integration.cli_version
        COMMAND $<TARGET_FILE:argus_cli> --version
    )
endif()
