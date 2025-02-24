{
    "variables": {
      "boost_version%": "1.87.0",
      "boost_version_underscore%": "1_87_0",
      "boost_version_majmin_underscore%": "1_87",
      "msvc_version%": "vc142",
    },
    "targets": [
        {
            "target_name": "desktop",
            "cflags!": [ "-fno-exceptions" ],
            "cflags_cc!": [ "-fno-exceptions" ],
            "sources": [ "src/native/desktop/desktop.cc" ],
            "include_dirs": [
                "<!@(node -p \"require('node-addon-api').include\")",
            ],
            "defines": [ "NAPI_DISABLE_CPP_EXCEPTIONS" ]
        },
        {
            "target_name": "dock",
            "cflags!": [ "-fno-exceptions" ],
            "cflags_cc!": [ "-fno-exceptions" ],
            "include_dirs": [
              "<!@(node -p \"require('node-addon-api').include\")",
            ],
            "defines": [ "NAPI_DISABLE_CPP_EXCEPTIONS" ],
            "conditions": [
              [
                'OS=="mac"',
                {
                  "sources": ["src/native/dock/dock_mac.mm"],
                  "link_settings": {
                    "libraries": ["AppKit.framework"]
                  },
                },
                'OS!="mac"',
                {
                  "sources": ["src/native/dock/dock.cc"],
                }
              ]
            ]
        },
        {
            "target_name": "license",
            "cflags!": [ "-fno-exceptions" ],
            "cflags_cc!": [ "-fno-exceptions" ],
            "sources": [ "src/native/license/license.cc" ],
            "include_dirs": [
              "<!@(node -p \"require('node-addon-api').include\")",
            ],
            "defines": [ "NAPI_DISABLE_CPP_EXCEPTIONS" ],
            "conditions": [
              [
                'OS=="win"',
                {
                  "variables": {
                    "rstudio_dep_root%": "../../../dependencies/windows",
                  },
                  "link_settings": {
                    "libraries": ["libcrypto", "libssl", "Crypt32", "WS2_32"],
                    "library_dirs": [
                      "../../../dependencies/windows/openssl-3.1.4/openssl-3.1.4-release-64/lib", #
                      "c:/rstudio-tools/dependencies/windows/openssl-3.1.4/openssl-3.1.4-release-64/lib", # build location
                    ]
                  },
                  "include_dirs": [
                    "<(rstudio_dep_root)/boost-<(boost_version)-win-ms<(msvc_version)-release-static/boost64/include/boost-<(boost_version_majmin_underscore)",
                    "<(rstudio_dep_root)/openssl-3.1.4/openssl-3.1.4-release-64/include", # dev location
                    "c:/rstudio-tools/dependencies/windows/openssl-3.1.4/openssl-3.1.4-release-64/include", # build location for openssl
                    "c:/rstudio-tools/dependencies/windows/boost-<(boost_version)-win-ms<(msvc_version)-release-static/boost64/include/boost-<(boost_version_majmin_underscore)", # build location for boost
                  ],
                },
                'OS=="mac"',
                {
                  # Mac can use x86_64 for Apple Silicon
                  "variables": {
                    "rstudio_dep_root%": "/opt/rstudio-tools/x86_64",
                  },
                  "include_dirs": [
                    "<(rstudio_dep_root)/boost/boost_<(boost_version_underscore)/include", # dev location
                    "<!(echo $HOMEBREW_PREFIX)/opt/openssl@1.1/include",
                    "<!(echo $RSTUDIO_TOOLS_ROOT)/boost/boost_<(boost_version_underscore)/include", # build location for boost
                    "<!(echo $HOME)/homebrew/x86_64/opt/openssl@1.1/include", # build location for openssl
                  ],
                },
                'OS=="linux"',
                {
                  "link_settings": {
                    "ldflags": ["-Wl,--no-as-needed", "-lssl", "-lcrypto"],
                  },
                  "include_dirs": [
                    "<(rstudio_dep_root)/boost/boost_<(boost_version_underscore)/include",
                    "/usr/include",
                  ],
                  "conditions": [
                    ['target_arch=="x64"', {
                        "variables": {
                          "rstudio_dep_root%": "/opt/rstudio-tools/x86_64",
                        },
                      },
                      'target_arch=="arm64"', {
                        "variables": {
                          "rstudio_dep_root%": "/opt/rstudio-tools/aarch64",
                        },
                      },
                    ],
                  ],
                },
              ]
            ],
        },
        {
            "target_name": "copy",
            "type": "none",
            "dependencies": [ "desktop", "dock", "license" ],
            "copies": [
                {
                    "files": [
                      "<(module_root_dir)/build/Release/desktop.node",
                      "<(module_root_dir)/build/Release/dock.node",
                      "<(module_root_dir)/build/Release/license.node",
                    ],
                    "destination": "<(module_root_dir)/src/native"
                }
            ],
        },
    ]
}
