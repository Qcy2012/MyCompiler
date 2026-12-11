add_executable(sema_demo
    main.cpp
)
target_link_libraries(sema_demo PRIVATE myc_sema myc_parser myc_lexer)