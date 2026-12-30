cmake_minimum_required(VERSION 3.16)

project(IntelliFS VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_library(intellifs_filesystem STATIC
  src/filesystem/file_system.cpp
  src/filesystem/file_system_file.cpp
  src/filesystem/file_system_directory.cpp
  src/filesystem/file_system_search.cpp
  src/filesystem/file_system_symbolic_link.cpp
  src/filesystem/file_system_recycle_bin.cpp
  src/filesystem/file_system_persistence.cpp
  src/filesystem/file_system_metadata.cpp
  src/filesystem/file_system_permissions.cpp
)

add_library(intellifs_commands STATIC
  src/commands/rename_file_command.cpp
  src/commands/create_file_command.cpp
  src/commands/delete_file_command.cpp
  src/commands/move_file_command.cpp
  src/commands/copy_file_command.cpp
)

target_link_libraries(intellifs_commands
  PUBLIC intellifs_filesystem
)

add_library(intellifs_ui STATIC
  src/ui/directory_tree_model.h
  src/ui/directory_tree_model.cpp
  src/ui/file_list_model.h
  src/ui/file_list_model.cpp
  src/ui/entry_dialogs.h
  src/ui/entry_dialogs.cpp
  src/ui/code_syntax_highlighter.h
  src/ui/code_syntax_highlighter.cpp
  src/ui/search_results_model.h
  src/ui/search_results_model.cpp
  src/ui/numeric_column_delegate.h
  src/ui/numeric_column_delegate.cpp
  src/ui/error_reporter.h
  src/ui/error_reporter.cpp
  src/ui/input_validation.h
  src/ui/input_validation.cpp
  src/ui/duplicate_name_dialog.h
  src/ui/duplicate_name_dialog.cpp
  src/ui/file_filter_proxy_model.h
  src/ui/file_filter_proxy_model.cpp
  src/ui/advanced_filter_dialog.h
  src/ui/advanced_filter_dialog.cpp
  src/ui/file_properties_dialog.h
  src/ui/file_properties_dialog.cpp
  src/ui/recycle_bin_dialog.h
  src/ui/recycle_bin_dialog.cpp
  src/ui/main_window.h
  src/ui/main_window.cpp
  src/ui/text_editor_widget.h
  src/ui/text_editor_widget.cpp
  src/ui/style_icons.h
  src/ui/style_icons.cpp
)

target_link_libraries(intellifs_ui
  PUBLIC Qt6::Widgets intellifs_filesystem intellifs_commands
)

add_executable(IntelliFS src/main.cpp)

target_link_libraries(IntelliFS
  PRIVATE intellifs_ui
)

enable_testing()

add_executable(test_array tests/test_main.cpp)
add_executable(test_linked_list tests/test_linked_list.cpp)
add_executable(test_directory tests/test_directory.cpp)
add_executable(test_nary_tree tests/test_nary_tree.cpp)
add_executable(test_stack tests/test_stack.cpp)
add_executable(test_hash_map tests/test_hash_map.cpp)
add_executable(test_block_manager tests/test_block_manager.cpp)
add_executable(test_file_index tests/test_file_index.cpp)
add_executable(test_file_system tests/test_file_system.cpp)
add_executable(test_queue tests/test_queue.cpp)
add_executable(test_graph tests/test_graph.cpp)
add_executable(test_path_resolver tests/test_path_resolver.cpp)
add_executable(test_copy_file tests/test_copy_file.cpp)
add_executable(test_copy_directory tests/test_copy_directory.cpp)
add_executable(test_move_operations tests/test_move_operations.cpp)
add_executable(test_file_system_search tests/test_file_system_search.cpp)

add_executable(
  test_rename_file_command
  tests/test_rename_file_command.cpp
)

add_executable(
  test_create_file_command
  tests/test_create_file_command.cpp
)

add_executable(
  test_delete_file_command
  tests/test_delete_file_command.cpp
)

add_executable(
  test_move_file_command
  tests/test_move_file_command.cpp
)

add_executable(
  test_copy_file_command
  tests/test_copy_file_command.cpp
)

target_link_libraries(test_file_system PRIVATE intellifs_filesystem)
target_link_libraries(test_copy_file PRIVATE intellifs_filesystem)
target_link_libraries(test_copy_directory PRIVATE intellifs_filesystem)
target_link_libraries(test_move_operations PRIVATE intellifs_filesystem)
target_link_libraries(test_file_system_search PRIVATE intellifs_filesystem)
add_executable(test_recycle_bin tests/test_recycle_bin.cpp)
target_link_libraries(test_recycle_bin PRIVATE intellifs_filesystem)
add_executable(test_disk_content_persistence tests/test_disk_content_persistence.cpp)
target_link_libraries(test_disk_content_persistence PRIVATE intellifs_filesystem)
add_executable(test_symbolic_links tests/test_symbolic_links.cpp)
target_link_libraries(test_symbolic_links PRIVATE intellifs_filesystem)

target_link_libraries(test_rename_file_command PRIVATE intellifs_commands)
target_link_libraries(test_create_file_command PRIVATE intellifs_commands)
target_link_libraries(test_delete_file_command PRIVATE intellifs_commands)
target_link_libraries(test_move_file_command PRIVATE intellifs_commands)
target_link_libraries(test_copy_file_command PRIVATE intellifs_commands)

add_test(NAME array COMMAND test_array)
add_test(NAME linked_list COMMAND test_linked_list)
add_test(NAME directory COMMAND test_directory)
add_test(NAME nary_tree COMMAND test_nary_tree)
add_test(NAME stack COMMAND test_stack)
add_test(NAME hash_map COMMAND test_hash_map)
add_test(NAME block_manager COMMAND test_block_manager)
add_test(NAME file_index COMMAND test_file_index)
add_test(NAME file_system COMMAND test_file_system)
add_test(NAME queue COMMAND test_queue)
add_test(NAME graph COMMAND test_graph)
add_test(NAME path_resolver COMMAND test_path_resolver)
add_test(NAME copy_file COMMAND test_copy_file)
add_test(NAME copy_directory COMMAND test_copy_directory)
add_test(NAME move_operations COMMAND test_move_operations)
add_test(NAME file_system_search COMMAND test_file_system_search)

add_test(NAME rename_file_command COMMAND test_rename_file_command)
add_test(NAME create_file_command COMMAND test_create_file_command)
add_test(NAME delete_file_command COMMAND test_delete_file_command)
add_test(NAME move_file_command COMMAND test_move_file_command)
add_test(NAME copy_file_command COMMAND test_copy_file_command)

add_executable(
  test_text_editor_backend
  tests/test_text_editor_backend.cpp
)

target_link_libraries(
  test_text_editor_backend
  PRIVATE intellifs_filesystem
)

add_test(
  NAME text_editor_backend
  COMMAND test_text_editor_backend
)

add_executable(
  test_error_handling
  tests/test_error_handling.cpp
)

target_link_libraries(
  test_error_handling
  PRIVATE intellifs_filesystem
)

add_test(
  NAME error_handling
  COMMAND test_error_handling
)

add_executable(
  test_integration_e2e
  tests/test_integration_e2e.cpp
)

target_link_libraries(
  test_integration_e2e
  PRIVATE intellifs_filesystem intellifs_commands
)

add_test(
  NAME integration_e2e
  COMMAND test_integration_e2e
)

add_executable(
  test_ui_integration
  tests/test_ui_integration.cpp
)

target_link_libraries(
  test_ui_integration
  PRIVATE intellifs_ui Qt6::Test
)

add_test(
  NAME ui_integration
  COMMAND test_ui_integration
)
set_tests_properties(ui_integration PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(
  test_command_history
  tests/test_command_history.cpp
)

target_link_libraries(
  test_command_history
  PRIVATE intellifs_commands
)

add_test(
  NAME command_history
  COMMAND test_command_history
)

add_test(NAME symbolic_links COMMAND test_symbolic_links)
add_test(NAME recycle_bin COMMAND test_recycle_bin)
add_test(NAME disk_content_persistence COMMAND test_disk_content_persistence)
add_executable(test_filesystem_persistence tests/test_filesystem_persistence.cpp)
target_link_libraries(test_filesystem_persistence PRIVATE intellifs_filesystem)
add_test(NAME filesystem_persistence COMMAND test_filesystem_persistence)
