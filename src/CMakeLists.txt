add_executable(myc_ir_demo
    main.cpp
)
target_link_libraries(myc_ir_demo PRIVATE myc_backend myc_middle myc_sema myc_parser myc_lexer myc_support)