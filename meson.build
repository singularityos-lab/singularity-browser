project('singularity-browser', 'c',
  version: '0.1.0',
  meson_version: '>= 1.0.0'
)

i18n = import('i18n')
add_project_arguments('-DGETTEXT_PACKAGE="singularity-browser"', language: 'c')
subdir('po')

app_id = 'dev.sinty.browser'

if get_option('legacy_vala')
  add_languages('vala', native: false)
  gnome = import('gnome')

  gtk_dep     = dependency('sit-1')
  gee_dep     = dependency('gee-0.8')
  json_dep    = dependency('json-glib-1.0')
  xml_dep     = dependency('libxml-2.0')
  sqlite_dep  = dependency('sqlite3')
  soup_dep    = dependency('libsoup-3.0')
  webview_dep = dependency('sit-web-view')
  secret_dep  = dependency('libsecret-1')
  gnutls_dep  = dependency('gnutls')
  polkit_dep  = dependency('polkit-gobject-1')
  fido_dep    = dependency('libfido2')
  poppler_dep = dependency('poppler-glib')
  math_dep    = meson.get_compiler('c').find_library('m', required: true)
  gio_unix_dep = dependency('gio-unix-2.0')

  libsingularity_dep = dependency('singularity-1.0',
    fallback: ['libsingularity', 'libsingularity_dep']
  )

  if not meson.is_subproject() and libsingularity_dep.type_name() == 'internal'
    libsingularity_vapi_dir = join_paths(meson.project_build_root(), 'subprojects', 'libsingularity')
    add_project_arguments(['--vapidir=' + libsingularity_vapi_dir], language: 'vala')
  endif

  fido_lib    = static_library('browser-fido', 'legacy/src/fido_device.c', dependencies: [dependency('glib-2.0'), fido_dep])

  resources = gnome.compile_resources(
    'singularity-browser-resources',
    'legacy/resources/dev.sinty.browser.gresource.xml',
    source_dir: 'legacy/resources'
  )

  core = files(
    'legacy/src/address.vala',
    'legacy/src/util.vala',
    'legacy/src/store.vala',
    'legacy/src/bookmark_import.vala',
    'legacy/src/filter_compiler.vala',
    'legacy/src/reader.vala',
  )

  executable('singularity-browser',
    core + files(
      'legacy/src/main.vala',
      'legacy/src/services.vala',
      'legacy/src/profile.vala',
      'legacy/src/content_blocker.vala',
      'legacy/src/keyring.vala',
      'legacy/src/passwords.vala',
      'legacy/src/passkey_crypto.vapi',
      'legacy/src/passkey_crypto.c',
      'legacy/src/webauthn.vala',
      'legacy/src/webauthn_ui.vala',
      'legacy/src/fido_device.vapi',
      'legacy/src/cable_crypto.vapi',
      'legacy/src/cable_crypto.c',
      'legacy/src/cable.vala',
      'legacy/src/cable_session.vala',
      'legacy/src/vault_crypto.vapi',
      'legacy/src/vault_crypto.c',
      'legacy/src/vault_envelope.vala',
      'legacy/src/vault_roster.vala',
      'legacy/src/vault_ledger.vala',
      'legacy/src/vault_dataset.vala',
      'legacy/src/vault_keys.vala',
      'legacy/src/vault_sync.vala',
      'legacy/src/vault_bridge.vala',
      'legacy/src/vault_enrollment.vala',
      'legacy/src/vault_transport.vala',
      'legacy/src/extension_crypto.vapi',
      'legacy/src/extension_crypto.c',
      'legacy/src/crx.vala',
      'legacy/src/zip_archive.vala',
      'legacy/src/extension.vala',
      'legacy/src/extension_manager.vala',
      'legacy/src/extension_host.vala',
      'legacy/src/extension_ui.vala',
      'legacy/src/downloads.vala',
      'legacy/src/pages.vala',
      'legacy/src/one_time_code.vala',
      'legacy/src/tab.vala',
      'legacy/src/together.vala',
      'legacy/src/collab_bus.vala',
      'legacy/src/sketch.vala',
      'legacy/src/tile.vala',
      'legacy/src/url_bubble.vala',
      'legacy/src/webapps.vala',
      'legacy/src/print.vala',
      'legacy/src/search_provider.vala',
      'legacy/src/window.vala',
      'legacy/src/app.vala',
      'legacy/src/agent_intents.vala',
      'legacy/src/automation.vala',
    ) + resources,
    dependencies: [gtk_dep, gee_dep, json_dep, xml_dep, sqlite_dep, soup_dep, webview_dep,
                   secret_dep, poppler_dep, math_dep, gio_unix_dep, libsingularity_dep, gnutls_dep, polkit_dep],
    link_with: fido_lib,
    include_directories: include_directories('legacy/src'),
    install: true,
    install_rpath: get_option('prefix') / get_option('libdir')
  )

  browser_test = executable('browser-test',
    core + files('legacy/tests/browser_test.vala'),
    dependencies: [gtk_dep, gee_dep, json_dep, xml_dep, sqlite_dep, math_dep],
  )
  foreach suite : ['address', 'store', 'import', 'filters', 'reader']
    test(suite, browser_test,
      args: ['-p', '/' + suite],
      env: ['TMPDIR=' + meson.current_build_dir(), 'BROWSER_FIXTURES=' + meson.current_source_dir() / 'browser' / 'tests' / 'fixtures'])
  endforeach

  filter_check = executable('filter-webkit-check',
    core + files('legacy/tests/filter_webkit_check.vala'),
    dependencies: [gtk_dep, gee_dep, json_dep, xml_dep, sqlite_dep, webview_dep, math_dep],
  )
  test('filters-webkit', filter_check,
    env: ['TMPDIR=' + meson.current_build_dir(), 'BROWSER_FIXTURES=' + meson.current_source_dir() / 'browser' / 'tests' / 'fixtures'],
    timeout: 120)

  password_check = executable('password-webkit-check',
    core + files('legacy/src/keyring.vala', 'legacy/src/passwords.vala', 'legacy/tests/password_webkit_check.vala'),
    dependencies: [gtk_dep, gee_dep, json_dep, xml_dep, sqlite_dep, webview_dep, soup_dep, secret_dep, math_dep],
  )

  secret_check = executable('password-secret-check',
    core + files('legacy/src/keyring.vala', 'legacy/src/passwords.vala', 'legacy/tests/password_secret_check.vala'),
    dependencies: [gtk_dep, gee_dep, json_dep, xml_dep, sqlite_dep, secret_dep, math_dep],
  )

  webauthn_test = executable('webauthn-test',
    core + files('legacy/src/passkey_crypto.vapi', 'legacy/src/passkey_crypto.c', 'legacy/src/keyring.vala', 'legacy/src/webauthn.vala', 'legacy/tests/webauthn_test.vala'),
    dependencies: [gtk_dep, gee_dep, json_dep, xml_dep, sqlite_dep, secret_dep, gnutls_dep, math_dep],
    include_directories: include_directories('legacy/src'),
  )
  test('webauthn', webauthn_test)

  cable_test = executable('cable-test',
    core + files('legacy/src/passkey_crypto.vapi', 'legacy/src/passkey_crypto.c', 'legacy/src/cable_crypto.vapi', 'legacy/src/cable_crypto.c', 'legacy/src/keyring.vala', 'legacy/src/webauthn.vala', 'legacy/src/cable.vala', 'legacy/tests/cable_test.vala'),
    dependencies: [gtk_dep, gee_dep, json_dep, xml_dep, sqlite_dep, secret_dep, gnutls_dep, math_dep],
    include_directories: include_directories('legacy/src'),
  )
  test('cable', cable_test, env: ['CABLE_RESPONDER=' + meson.current_source_dir() / 'browser' / 'tests' / 'fixtures' / 'cable_responder.py'])

  extension_test = executable('extension-test',
    files('legacy/src/extension_crypto.vapi', 'legacy/src/extension_crypto.c', 'legacy/src/crx.vala', 'legacy/src/zip_archive.vala', 'legacy/src/extension.vala', 'legacy/src/extension_manager.vala', 'legacy/tests/extension_test.vala'),
    dependencies: [gtk_dep, gee_dep, json_dep, soup_dep, gnutls_dep],
    include_directories: include_directories('legacy/src'),
  )
  test('extensions', extension_test, env: ['TMPDIR=' + meson.current_build_dir(), 'BROWSER_FIXTURES=' + meson.current_source_dir() / 'browser' / 'tests' / 'fixtures'])

  executable('singularity-browser-mcp',
    files('legacy/src/mcp/webdriver.vala', 'legacy/src/mcp/browser_mcp.vala'),
    dependencies: [gee_dep, json_dep, soup_dep, gio_unix_dep],
    install: true,
  )

  extension_store_check = executable('extension-store-check',
    files('legacy/src/extension_crypto.vapi', 'legacy/src/extension_crypto.c', 'legacy/src/crx.vala', 'legacy/src/zip_archive.vala', 'legacy/src/extension.vala', 'legacy/src/extension_manager.vala', 'legacy/tests/extension_store_check.vala'),
    dependencies: [gtk_dep, gee_dep, json_dep, soup_dep, gnutls_dep],
    include_directories: include_directories('legacy/src'),
  )

  password_import_test = executable('password-import-test',
    core + files('legacy/src/keyring.vala', 'legacy/src/passwords.vala', 'legacy/tests/password_import_test.vala'),
    dependencies: [gtk_dep, gee_dep, json_dep, xml_dep, sqlite_dep, secret_dep, math_dep],
  )
  test('password-import', password_import_test)

  vault_test = executable('vault-test',
    files('legacy/src/vault_crypto.vapi', 'legacy/src/vault_crypto.c', 'legacy/src/vault_envelope.vala', 'legacy/src/vault_roster.vala', 'legacy/src/vault_ledger.vala', 'legacy/src/vault_dataset.vala', 'legacy/tests/vault_test.vala', 'legacy/tests/vault_ledger_test.vala', 'legacy/tests/vault_dataset_test.vala'),
    dependencies: [gtk_dep, gnutls_dep, gee_dep, json_dep, sqlite_dep],
    include_directories: include_directories('legacy/src'),
  )

  vault_transport_check = executable('vault-transport-check',
    files('legacy/src/vault_crypto.vapi', 'legacy/src/vault_crypto.c', 'legacy/src/vault_envelope.vala', 'legacy/src/vault_roster.vala', 'legacy/src/vault_ledger.vala', 'legacy/src/vault_transport.vala', 'legacy/tests/vault_transport_check.vala'),
    dependencies: [gtk_dep, gnutls_dep, gee_dep, json_dep, sqlite_dep, soup_dep, libsingularity_dep],
    include_directories: include_directories('legacy/src'),
  )

  vault_keys_check = executable('vault-keys-check',
    core + files('legacy/src/profile.vala', 'legacy/src/vault_crypto.vapi', 'legacy/src/vault_crypto.c', 'legacy/src/vault_envelope.vala', 'legacy/src/vault_roster.vala', 'legacy/src/vault_ledger.vala', 'legacy/src/vault_transport.vala', 'legacy/src/keyring.vala', 'legacy/src/vault_keys.vala', 'legacy/tests/vault_keys_check.vala'),
    dependencies: [gtk_dep, gnutls_dep, gee_dep, json_dep, sqlite_dep, soup_dep, libsingularity_dep, secret_dep, webview_dep, xml_dep, math_dep],
    include_directories: include_directories('legacy/src'),
  )

  vault_sync_check = executable('vault-sync-check',
    core + files('legacy/src/profile.vala', 'legacy/src/vault_crypto.vapi', 'legacy/src/vault_crypto.c', 'legacy/src/vault_envelope.vala', 'legacy/src/vault_roster.vala', 'legacy/src/vault_ledger.vala', 'legacy/src/vault_dataset.vala', 'legacy/src/vault_transport.vala', 'legacy/src/keyring.vala', 'legacy/src/vault_keys.vala', 'legacy/src/vault_sync.vala', 'legacy/tests/vault_sync_check.vala'),
    dependencies: [gtk_dep, gnutls_dep, gee_dep, json_dep, sqlite_dep, soup_dep, libsingularity_dep, secret_dep, webview_dep, xml_dep, math_dep],
    include_directories: include_directories('legacy/src'),
  )

  vault_bridge_check = executable('vault-bridge-check',
    core + files('legacy/src/profile.vala', 'legacy/src/keyring.vala', 'legacy/src/passwords.vala', 'legacy/src/vault_crypto.vapi', 'legacy/src/vault_crypto.c', 'legacy/src/vault_envelope.vala', 'legacy/src/vault_roster.vala', 'legacy/src/vault_ledger.vala', 'legacy/src/vault_dataset.vala', 'legacy/src/vault_transport.vala', 'legacy/src/vault_keys.vala', 'legacy/src/vault_sync.vala', 'legacy/src/vault_bridge.vala', 'legacy/tests/vault_bridge_check.vala'),
    dependencies: [gtk_dep, gnutls_dep, gee_dep, json_dep, sqlite_dep, soup_dep, libsingularity_dep, secret_dep, webview_dep, xml_dep, math_dep],
    include_directories: include_directories('legacy/src'),
  )

  vault_enrollment_check = executable('vault-enrollment-check',
    core + files('legacy/src/profile.vala', 'legacy/src/keyring.vala', 'legacy/src/passwords.vala', 'legacy/src/vault_crypto.vapi', 'legacy/src/vault_crypto.c', 'legacy/src/vault_envelope.vala', 'legacy/src/vault_roster.vala', 'legacy/src/vault_ledger.vala', 'legacy/src/vault_dataset.vala', 'legacy/src/vault_transport.vala', 'legacy/src/vault_keys.vala', 'legacy/src/vault_sync.vala', 'legacy/src/vault_bridge.vala', 'legacy/src/vault_enrollment.vala', 'legacy/tests/vault_enrollment_check.vala'),
    dependencies: [gtk_dep, gnutls_dep, gee_dep, json_dep, sqlite_dep, soup_dep, libsingularity_dep, secret_dep, webview_dep, xml_dep, math_dep],
    include_directories: include_directories('legacy/src'),
  )
else
  foundation_programs = {
    'singularity-browser': get_option('foundation_binary'),
    'singularity-browser-mcp': get_option('foundation_mcp'),
  }

  foreach program, built : foundation_programs
    if built == ''
      run_command('foundation', 'package', 'prepare', meson.current_source_dir(), check: true)
      custom_target(program,
        output: program,
        command: [find_program('foundationc'), 'build', meson.current_source_dir() / program, '-o', '@OUTPUT@'],
        build_always_stale: true,
        build_by_default: true,
        install: true,
        install_dir: get_option('bindir')
      )
    else
      install_data(built,
        rename: program,
        install_mode: 'rwxr-xr-x',
        install_dir: get_option('bindir')
      )
    endif
  endforeach

  install_data(
    'data/icons/symbolic/browser-tile-drag-symbolic.svg',
    'data/icons/symbolic/browser-tabs-symbolic.svg',
    'data/icons/symbolic/browser-reader-symbolic.svg',
    'data/icons/symbolic/browser-private-symbolic.svg',
    'data/icons/symbolic/browser-download-active-symbolic.svg',
    install_dir: get_option('datadir') / 'singularity-browser' / 'icons' / 'hicolor' / 'scalable' / 'actions'
  )
endif

install_data('data/singularity-webdriver', install_dir: get_option('bindir'), install_mode: 'rwxr-xr-x')

conf = configuration_data()
conf.set('APP_ID', app_id)
conf.set('NAME', 'Browser')
conf.set('OBJECT_PATH', '/' + app_id.replace('.', '/'))
conf.set('bindir', get_option('prefix') / get_option('bindir'))

configure_file(
  input: 'data/browser.desktop.in',
  output: app_id + '.desktop',
  configuration: conf,
  install: true,
  install_dir: get_option('datadir') / 'applications'
)
configure_file(
  input: 'data/browser.search-provider.ini.in',
  output: app_id + '.ini',
  configuration: conf,
  install: true,
  install_dir: get_option('datadir') / 'singularity' / 'search-providers'
)
configure_file(
  input: 'data/browser.service.in',
  output: app_id + '.service',
  configuration: conf,
  install: true,
  install_dir: get_option('datadir') / 'dbus-1' / 'services'
)

install_data('data/dev.sinty.browser.passkey.policy',
  install_dir: get_option('datadir') / 'polkit-1' / 'actions'
)

install_data('data/dev.sinty.browser.gschema.xml',
  install_dir: get_option('datadir') / 'glib-2.0' / 'schemas'
)

install_data('data/capabilities/dev.sinty.Collab.Page1.ini',
  install_dir: get_option('datadir') / 'singularity' / 'capabilities'
)

install_data('data/dev.sinty.browser.json',
  install_dir: get_option('datadir') / 'singularity' / 'app-settings'
)

install_data('data/icons/dev.sinty.browser.svg', 'data/icons/dev.sinty.browser-private.svg',
  install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps'
)

iride = find_program('iride', required: get_option('iride'))
if iride.found()
  custom_target('iride-icon-dev-sinty-browser',
    input: 'data/icons/iride/dev.sinty.browser/iride.json',
    output: 'dev.sinty.browser.iride',
    depend_files: files(
      'data/icons/iride/dev.sinty.browser/layers/000.svg',
      'data/icons/iride/dev.sinty.browser/layers/001.svg',
      'data/icons/iride/dev.sinty.browser/layers/002.svg',
      'data/icons/iride/dev.sinty.browser/layers/003.svg',
      'data/icons/iride/dev.sinty.browser/layers/004.svg',
      'data/icons/iride/dev.sinty.browser/layers/005.svg',
      'data/icons/iride/dev.sinty.browser/layers/006.svg',
      'data/icons/iride/dev.sinty.browser/layers/007.svg',
      'data/icons/iride/dev.sinty.browser/layers/008.svg',
      'data/icons/iride/dev.sinty.browser/layers/009.svg',
      'data/icons/iride/dev.sinty.browser/layers/010.svg',
      'data/icons/iride/dev.sinty.browser/layers/011.svg',
      'data/icons/iride/dev.sinty.browser/layers/012.svg',
      'data/icons/iride/dev.sinty.browser/layers/013.svg',
    ),
    command: [iride, 'build', meson.current_source_dir() / 'data' / 'icons' / 'iride' / 'dev.sinty.browser', '@OUTPUT@'],
    install: true,
    install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps'
  )
endif

if iride.found()
  custom_target('iride-icon-dev-sinty-browser-private',
    input: 'data/icons/iride/dev.sinty.browser-private/iride.json',
    output: 'dev.sinty.browser-private.iride',
    depend_files: files(
      'data/icons/iride/dev.sinty.browser-private/layers/000.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/001.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/002.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/003.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/004.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/005.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/006.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/007.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/008.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/009.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/010.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/011.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/012.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/013.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/014.svg',
      'data/icons/iride/dev.sinty.browser-private/layers/015.svg',
    ),
    command: [iride, 'build', meson.current_source_dir() / 'data' / 'icons' / 'iride' / 'dev.sinty.browser-private', '@OUTPUT@'],
    install: true,
    install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps'
  )
endif

install_data('data/icons/symbolic/browser-private-symbolic.svg',
  rename: app_id + '-private-symbolic.svg',
  install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'symbolic' / 'apps'
)

install_subdir('guide/C',
  install_dir: get_option('datadir') / 'singularity' / 'help'
)
