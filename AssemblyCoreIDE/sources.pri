# qmake counterpart of sources.cmake (tests/check_build_files.py keeps them equal).
IDE_DIR = $$PWD
INCLUDEPATH += $$IDE_DIR/services $$IDE_DIR/ui
# Qt 6.5 needs stdext::make_checked_array_iterator, which the Visual Studio 2026 STL dropped (ui/msvc_stdext_compat.h)
win32-msvc*: QMAKE_CXXFLAGS += /FI$$shell_quote($$IDE_DIR/ui/msvc_stdext_compat.h) /external:anglebrackets /external:W0

SERVICE_SOURCES = \
    $$IDE_DIR/services/fs.cpp \
    $$IDE_DIR/services/project.cpp \
    $$IDE_DIR/services/workspace.cpp \
    $$IDE_DIR/services/project_edit.cpp \
    $$IDE_DIR/services/drafts.cpp \
    $$IDE_DIR/services/v24_upgrade.cpp \
    $$IDE_DIR/services/new_project.cpp \
    $$IDE_DIR/services/build.cpp \
    $$IDE_DIR/services/settings.cpp \
    $$IDE_DIR/services/settings_catalog.cpp \
    $$IDE_DIR/services/editing.cpp \
    $$IDE_DIR/services/artifacts.cpp \
    $$IDE_DIR/services/sim_session.cpp \
    $$IDE_DIR/services/debugger.cpp \
    $$IDE_DIR/services/hardware_link.cpp \
    $$IDE_DIR/services/block_link.cpp \
    $$IDE_DIR/services/sim_params_store.cpp \
    $$IDE_DIR/services/auto_debug.cpp \
    $$IDE_DIR/services/auto_fix.cpp \
    $$IDE_DIR/services/exec_values.cpp \
    $$IDE_DIR/services/isa_layout.cpp \
    $$IDE_DIR/services/isa_route.cpp \
    $$IDE_DIR/services/instr_params.cpp \
    $$IDE_DIR/services/sim_compare.cpp \
    $$IDE_DIR/services/trace_ring.cpp \
    $$IDE_DIR/services/live_relay.cpp \
    $$IDE_DIR/services/adapters/link_registry.cpp \
    $$IDE_DIR/services/adapters/ch341_sdk_provider.cpp \
    $$IDE_DIR/services/adapters/xfer_plan.cpp \
    $$IDE_DIR/services/adapters/lease_book.cpp \
    $$IDE_DIR/services/adapters/adapter_watch.cpp \
    $$IDE_DIR/services/edge_plan.cpp \
    $$IDE_DIR/services/edge_scan.cpp \
    $$IDE_DIR/services/hw_report.cpp \
    $$IDE_DIR/services/blocks/block_theme.cpp \
    $$IDE_DIR/services/blocks/block_shapes.cpp \
    $$IDE_DIR/services/blocks/block_layout.cpp \
    $$IDE_DIR/services/blocks/block_session.cpp \
    $$IDE_DIR/services/blocks/block_drop.cpp \
    $$IDE_DIR/services/blocks/block_tidy.cpp \
    $$IDE_DIR/services/blocks/block_catalog.cpp

UI_SOURCES = \
    $$IDE_DIR/ui/qt_dispatcher.cpp \
    $$IDE_DIR/ui/theme.cpp \
    $$IDE_DIR/ui/syntax_highlighter.cpp \
    $$IDE_DIR/ui/code_editor.cpp \
    $$IDE_DIR/ui/panels.cpp \
    $$IDE_DIR/ui/debug_panels.cpp \
    $$IDE_DIR/ui/build_summary_panel.cpp \
    $$IDE_DIR/ui/project_panel.cpp \
    $$IDE_DIR/ui/resource_dirs.cpp \
    $$IDE_DIR/ui/new_project_wizard.cpp \
    $$IDE_DIR/ui/settings_dialog.cpp \
    $$IDE_DIR/ui/welcome_page.cpp \
    $$IDE_DIR/ui/help_windows.cpp \
    $$IDE_DIR/ui/hw_diagnostics.cpp \
    $$IDE_DIR/ui/templates.cpp \
    $$IDE_DIR/ui/find_bar.cpp \
    $$IDE_DIR/ui/main_window.cpp \
    $$IDE_DIR/ui/i18n.cpp \
    $$IDE_DIR/ui/app_shell.cpp \
    $$IDE_DIR/ui/hardware_designer.cpp \
    $$IDE_DIR/ui/document_tab.cpp \
    $$IDE_DIR/ui/block_painter.cpp \
    $$IDE_DIR/ui/block_scene.cpp \
    $$IDE_DIR/ui/block_view.cpp \
    $$IDE_DIR/ui/generated_code_pane.cpp \
    $$IDE_DIR/ui/block_editor.cpp \
    $$IDE_DIR/ui/comment_edit.cpp \
    $$IDE_DIR/ui/field_editor.cpp \
    $$IDE_DIR/ui/block_toolbox.cpp \
    $$IDE_DIR/ui/cursor_bar.cpp \
    $$IDE_DIR/ui/isa_top_view.cpp \
    $$IDE_DIR/ui/eeprom_tool.cpp \
    $$IDE_DIR/ui/sim_panels.cpp \
    $$IDE_DIR/ui/custom_block_dialog.cpp \
    $$IDE_DIR/ui/block_texts.cpp \
    $$IDE_DIR/ui/readiness_texts.cpp \
    $$IDE_DIR/ui/param_texts.cpp \
    $$IDE_DIR/ui/typeblock_box.cpp

# headers that declare Q_OBJECT classes (qmake runs moc on the HEADERS it is given)
UI_MOC_HEADERS = \
    $$IDE_DIR/ui/code_editor.h \
    $$IDE_DIR/ui/find_bar.h \
    $$IDE_DIR/ui/main_window.h \
    $$IDE_DIR/ui/app_shell.h \
    $$IDE_DIR/ui/hardware_designer.h \
    $$IDE_DIR/ui/block_view.h \
    $$IDE_DIR/ui/block_editor.h \
    $$IDE_DIR/ui/comment_edit.h \
    $$IDE_DIR/ui/field_editor.h \
    $$IDE_DIR/ui/block_toolbox.h \
    $$IDE_DIR/ui/custom_block_dialog.h \
    $$IDE_DIR/ui/typeblock_box.h \
    $$IDE_DIR/ui/generated_code_pane.h

# the translations (compiled .qm files are in the repository)
UI_RESOURCES = $$IDE_DIR/ui/translations/translations.qrc
