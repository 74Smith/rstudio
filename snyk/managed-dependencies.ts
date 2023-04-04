export type Dependency = {
  name: string
  version: string
  path: string
}

// Searched with the following grep to locate cpp files that do not posess our copyright
// This is a decent starting point for discovering dependencies
// grep -L -E "Copyright .+? [(Posit)|(RStudio)]" -R src/cpp --include=*.cpp --include=*.hpp --include=*.c --include=*.h --include=*.cc --include=*.cxx --include=*.hxx

export const MANAGED_DEPENDENCIES: Dependency[] = [
  {
    name: 'fmt',
    path: 'src/cpp/ext/fmt/include/fmt',
    version: '8.1.1'
  },
  {
    name: 'gsl-lite',
    path: 'src/cpp/ext/gsl',
    version: '0.34.0'
  },
  {
    name: 'websocketpp',
    path: 'src/cpp/ext/websocketpp',
    version: '0.5.1'
  },
  {
    name: 'gzlog',
    path: 'src/cpp/monitor/gzlog',
    version: '2.2'
  },
  {
    name: 'gzlog',
    path: 'src/cpp/monitor/include/monitor/gzlog',
    version: '2.2'
  },
  {
    name: 'limelm',
    path: 'src/cpp/activation/limelm',
    version: '4.3.1' // Maybe, this isn't for sure
  },
  {
    name: 'pamtester',
    path: 'src/cpp/server/pamtester/pamtester-0.1.2/src',
    version: '0.1.2'
  },
  {
    name: 'rapidjson',
    path: 'src/cpp/shared_core/include/shared_core/json/rapidjson',
    version: 'unknown version'
  },
  {
    name: 'sundown',
    path: 'src/cpp/core/markdown/sundown',
    version: '07d0d98cec0df93e07debbcf562cac9eaca998f8'
  },
  {
    name: 'zlib',
    path: 'src/cpp/core/zlib',
    version: '1.2.6'
  },
  {
    name: 'hunspell',
    path: 'src/cpp/core/spelling/hunspell',
    version: 'unknown'
  },
  {
    name: 'rapidxml',
    path: 'src/cpp/core/include/core/rapidxml',
    version: '1.13'
  },
  {
    name: 'cityhash',
    path: 'src/cpp/server/load_balancer',
    version: 'unknown'
  },
  {
    name: 'nginx',
    path: '/common/overlay/nginx/nginx-1.20.1.tar.gz',
    version: 'nginx-1.20.1'
  },
  {
    name: 'pcre',
    path: 'dependencies/common/overlay/pcre-8.32',
    version: '8.32'
  },
  {
    name: 'synctex',
    path: 'src/cpp/core/tex/synctex',
    version: '1.17'
  },
  {
    name: 'boost',
    path: '/opt/rstudio-tools/boost/boost_1_78_0',
    version: '1.78.0'
  },
  {
    name: 'crashpad',
    path: '/opt/rstudio-tools/crashpad',
    version: 'Our own fork'
  },
  {
    name: 'soci',
    path: '/opt/rstudio-tools/soci-4.0.3',
    version: '4.0.3'
  },
  {
    name: 'yamlcpp',
    path: '/opt/rstudio-tools/yaml-cpp/0.6.3',
    version: '0.6.3'
  },
];