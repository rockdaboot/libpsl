project('libpsl', 'c',
  version : files('version.txt'),
  meson_version : '>=0.60.0')

cc = meson.get_compiler('c')

enable_runtime = get_option('runtime')
enable_builtin = get_option('builtin')

# We need to know the build type to determine what .lib files we need on Visual Studio
# for dependencies that don't normally come with pkg-config files for Visual Studio builds
buildtype = get_option('buildtype')

notfound = dependency('', required : false)
libidn2_dep = notfound
libicu_dep = notfound
libicucore_dep = notfound
libicu_win_dep = notfound
libidn_dep = notfound
libunistring = notfound
networking_deps = notfound
libiconv_dep = notfound

link_language = 'c'

if enable_runtime == 'libicucore' or (host_machine.system() == 'darwin' and enable_runtime == 'auto')
  libicucore_dep = cc.find_library('icucore', has_headers : ['unicode/uidna.h'], required : false)
  if libicucore_dep.found()
    if enable_runtime == 'auto'
      enable_runtime = 'libicucore'
    endif
  elif enable_runtime == 'libicucore'
    error('You requested libicucore but it is not available.')
  endif
endif

if enable_runtime == 'libicu-win' or (host_machine.system() == 'windows' and enable_runtime == 'auto')
  libicu_win_dep = cc.find_library('icu', has_headers : ['icu.h'], required: false)
  if libicu_win_dep.found()
    if enable_runtime == 'auto'
      enable_runtime = 'libicu-win'
    endif
  elif enable_runtime == 'libicu-win'
    error('You requested libicu-win but it is not available.')
  endif
endif

# FIXME: Cleanup this when Meson gets 'feature-combo':
# https://github.com/mesonbuild/meson/issues/4566
# Dependency fallbacks would help too:
# https://github.com/mesonbuild/meson/pull/4595
if ['libidn2', 'auto'].contains(enable_runtime)
  libidn2_dep = dependency('libidn2', required : false)
  if not libidn2_dep.found() and cc.has_header('idn2.h')
    libidn2_dep = cc.find_library('idn2', required : false)
  endif
  if libidn2_dep.found()
    if enable_runtime == 'auto'
      enable_runtime = 'libidn2'
    endif
  elif enable_runtime == 'libidn2'
    error('You requested libidn2 but it is not installed.')
  endif
endif

if ['libicu', 'auto'].contains(enable_runtime)
  libicu_dep = dependency('icu-uc', 'ICU',
                          components: 'uc',
                          required : false)
  if libicu_dep.found()
    if enable_runtime == 'auto'
      enable_runtime = 'libicu'
    endif
    if add_languages('cpp', native : false)
        link_language = 'cpp'
    else
        error('C++ compiler is not available')
    endif
  elif enable_runtime == 'libicu'
    error('You requested libicu but it is not installed.')
  endif
endif

if ['libidn', 'auto'].contains(enable_runtime)
  libidn_dep = dependency('libidn', required : false)
  if not libidn_dep.found() and cc.has_header('idna.h')
    libidn_dep = cc.find_library('idn', required : false)
  endif
  if libidn_dep.found()
    if enable_runtime == 'auto'
      enable_runtime = 'libidn'
    endif
  elif enable_runtime == 'libidn'
    error('You requested libidn but it is not installed.')
  endif
endif

if libidn2_dep.found() or libidn_dep.found() or libicucore_dep.found()
  if not libicucore_dep.found()
    # Check for libunistring, we need it for psl_str_to_utf8lower()
    libunistring = cc.find_library('unistring')
  endif
  libiconv_dep = dependency('iconv')
endif

if host_machine.system() == 'windows'
  networking_deps = cc.find_library('ws2_32')
endif

if enable_runtime == 'auto'
  enable_runtime = 'no'
endif

config = configuration_data()
config.set_quoted('PACKAGE_VERSION', meson.project_version())
config.set('WITH_LIBIDN2', enable_runtime == 'libidn2')
config.set('WITH_LIBICU', enable_runtime == 'libicu')
config.set('WITH_LIBICUCORE', enable_runtime == 'libicucore')
config.set('WITH_LIBICU_WIN', enable_runtime == 'libicu-win')
config.set('WITH_LIBIDN', enable_runtime == 'libidn')
config.set('ENABLE_BUILTIN', enable_builtin)
config.set('HAVE_UNISTD_H', cc.check_header('unistd.h'))
config.set('HAVE_STDINT_H', cc.check_header('stdint.h'))
config.set('HAVE_DIRENT_H', cc.check_header('dirent.h'))
config.set('HAVE_CLOCK_GETTIME', cc.has_function('clock_gettime'))
config.set('HAVE_FMEMOPEN', cc.has_function('fmemopen'))
config.set('HAVE_NL_LANGINFO', cc.has_function('nl_langinfo'))
if cc.has_function_attribute('visibility')
  config.set('HAVE_VISIBILITY', 1)
endif
configure_file(output : 'config.h', configuration : config)

configinc = include_directories('.')
includedir = include_directories('include')

psl_distfile = get_option('psl_distfile')
psl_file = get_option('psl_file')
if psl_file == ''
  psl_file = join_paths(meson.current_source_dir(), 'list', 'public_suffix_list.dat')
endif
psl_test_file = get_option('psl_testfile')
if psl_test_file == ''
  psl_test_file = join_paths(meson.current_source_dir(), 'list', 'tests', 'tests.txt')
endif

python = find_program('python3', required : false)
if not python.found()
  python = find_program('python', required : false)
endif

pkgconfig = import('pkgconfig')

if cc.get_id() == 'msvc'
  if not cc.has_header_symbol('stdio.h', 'snprintf')
    if cc.has_header_symbol('stdio.h', '_snprintf')
      add_project_arguments('-Dsnprintf=_snprintf', language: 'c')
    endif
  endif
endif

# Shared configuration data for copyright date and version
_cdata = configuration_data()
_cdata.set('PACKAGE_VERSION', meson.project_version())
# Use a small C program for cross-platform date formatting (no Python/date dependency)
# Reads SOURCE_DATE_EPOCH for reproducible builds, falls back to current time
copyright_prog = '''
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int main(void) {
    const char *env = getenv("SOURCE_DATE_EPOCH");
    time_t epoch = env ? (time_t)atoll(env) : time(NULL);
    struct tm tm = *gmtime(&epoch);
    char buf[32];
    strftime(buf, sizeof(buf), "%B %Y", &tm);
    puts(buf);
    return 0;
}
'''
if add_languages('c', native : true, required : false)
  build_cc = meson.get_compiler('c', native : true)
  copyright_date = build_cc.run(copyright_prog).stdout().strip()
else
  # Cross build without a compiler for the build machine, e.g. MSVC on x64 set up for ARM64
  copyright_script = '''
import os, time
epoch = int(os.environ.get("SOURCE_DATE_EPOCH", time.time()))
print(time.strftime("%B %Y", time.gmtime(epoch)))
'''
  copyright_date = run_command(python, '-c', copyright_script, check : true).stdout().strip()
endif
_cdata.set('COPYRIGHT_MONTH', copyright_date.split()[0])
_cdata.set('COPYRIGHT_YEAR', copyright_date.split()[1])

subdir('include')
subdir('src')
subdir('tools')
if get_option('tests')
  subdir('tests')
  subdir('fuzz')
endif
subdir(join_paths('docs', 'libpsl'))
