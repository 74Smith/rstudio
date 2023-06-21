export type Dependency = {
  name: string
  version: string
  path: string
  disabled?: boolean
}

// Searched with the following grep to locate cpp files that do not posess our copyright
// This is a decent starting point for discovering dependencies
// grep -L -E "Copyright .+? [(Posit)|(RStudio)]" -R src/cpp --include=*.cpp --include=*.hpp --include=*.c --include=*.h --include=*.cc --include=*.cxx --include=*.hxx

export const UNMANAGED_DEPENDENCIES: Dependency[] = [
  {
    name: 'fmt',
    path: 'src/cpp/ext/fmt/include/fmt',
    version: '8.1.1'
  },
  {
    name: 'websocketpp',
    path: 'src/cpp/ext/websocketpp',
    version: '0.5.1'
  },
  {
    name: 'zlib',
    path: 'src/cpp/core/zlib',
    version: '1.2.13'
  },
  {
    name: 'nginx',
    path: 'build/src/cpp/server/nginx/build/src',
    version: 'nginx-1.24.0'
  },
  {
    name: 'pcre2',
    path: 'dependencies/common/overlay/pcre2-10.42',
    version: '10.42'
  },
  {
    name: 'crashpad',
    path: '/opt/rstudio-tools/x86_64/crashpad',
    version: 'Our own fork'
  },
  {
    name: 'soci',
    path: '/opt/rstudio-tools/x86_64/soci-4.0.3',
    version: '4.0.3'
  },
  {
    name: 'yamlcpp',
    path: '/opt/rstudio-tools/x86_64/yaml-cpp/0.6.3',
    version: '0.6.3'
  },
  {
    name: 'prometheus-cpp', // errors 
    path: 'src/cpp/ext/prometheus-cpp',
    version: '1.0.1',
    disabled: true
  },
  {
    name: 'gsl-lite', // nothing found
    path: 'src/cpp/ext/gsl',
    version: '0.34.0',
    disabled: true
  },
  {
    name: 'synctex', // no results
    path: 'src/cpp/core/tex/synctex',
    version: '1.17',
    disabled: true
  },
  {
    name: 'hunspell', // not found there's at least 1 vuln, can't tell if we're affected, it's low severity looks like
    path: 'src/cpp/core/spelling/hunspell',
    version: 'unknown',
    disabled: true
  },
  {
    name: 'rapidxml', // not found, don't see any vulns for it
    path: 'src/cpp/core/include/core/rapidxml',
    version: '1.13',
    disabled: true
  },
  {
    name: 'cityhash', // Not found, but there is a vuln https://www.cvedetails.com/cve/CVE-2012-6051/
    path: 'src/cpp/server/load_balancer',
    version: 'unknown',
    disabled: true
  },
  {
    name: 'boost', // Snyk just doesn't work for detecting this one doesn't look like we're affected by any vulns
    path: '/opt/rstudio-tools/x86_64/boost/boost_1_78_0',
    version: '1.78.0',
    disabled: true
  },
  {
    name: 'gzlog', //nothing found
    path: 'src/cpp/monitor/gzlog',
    version: '2.2',
    disabled: true
  },
  {
    name: 'gzlog', //nothing found
    path: 'src/cpp/monitor/include/monitor/gzlog',
    version: '2.2',
    disabled: true
  },
  {
    name: 'limelm', //nothing found, but not surprising
    path: 'src/cpp/activation/limelm',
    version: '4.3.1', // Maybe, this isn't for sure
    disabled: true
  },
  {
    name: 'pamtester', // nothing found
    path: 'src/cpp/server/pamtester/pamtester-0.1.2/src',
    version: '0.1.2',
    disabled: true
  },
  {
    name: 'rapidjson', // not found
    path: 'src/cpp/shared_core/include/shared_core/json/rapidjson',
    version: 'unknown version',
    disabled: true
  },
  {
    name: 'sundown', // not found, but it's been deprecated for 10.5 years https://github.com/vmg/sundown/commit/37728fb2d7137ff7c37d0a474cb827a8d6d846d8
    path: 'src/cpp/core/markdown/sundown',
    version: '07d0d98cec0df93e07debbcf562cac9eaca998f8',
    disabled: true
  }
];
