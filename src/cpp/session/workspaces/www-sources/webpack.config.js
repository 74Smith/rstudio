const path = require('path')
const TsconfigPathsPlugin = require('tsconfig-paths-webpack-plugin')
const ForkTsCheckerWebpackPlugin = require('fork-ts-checker-webpack-plugin')
const HtmlWebpackPlugin = require('html-webpack-plugin')
const CompressionPlugin = require('compression-webpack-plugin')
const { DefinePlugin } = require('webpack')

module.exports = (env, options) => {
  return {
  entry: './src/index.tsx',
  mode: 'development',
  plugins: [
    new ForkTsCheckerWebpackPlugin({
      async: false,
      eslint: {
        files: "./src/**/*"
      }
    }),
    // new webpack.ProgressPlugin()
    new HtmlWebpackPlugin({  // Also generate index.htm
      filename: path.resolve(__dirname, '../www-workspaces', 'index.htm'),
      template: path.resolve(__dirname, 'public/index.html')
    }),
    new HtmlWebpackPlugin({  // Also generate rdplaunch.htm
      filename: path.resolve(__dirname, '../www-workspaces', 'rdplaunch.htm'),
      template: path.resolve(__dirname, 'public/rdplaunch.html')
    }),
    new DefinePlugin({
      DEVELOPMENT: JSON.stringify(options.mode === 'development')
    }),
    new CompressionPlugin({
      filename: "[path][base].gz",
      algorithm: "gzip",
      test: /\.(js|css|html|svg)$/,
      threshold: 1024
    }),
    new CompressionPlugin({
      filename: "[path][base].br",
      algorithm: "brotliCompress",
      test: /\.(js|css|html|svg)$/,
      threshold: 1024
    })
  ],
  resolve: {
    extensions: [ ".tsx", ".ts", ".js", ".jsx" ],
    plugins: [ new TsconfigPathsPlugin() ]
  },
  output: {
    path: path.resolve(__dirname, '../www-workspaces/static/'),
    filename: '[name].[contenthash].js',
    clean: true
  },
  module: {
    rules: [ {
      test: /^[^.]+\.(ts|js)x?$/,
      exclude: [ /node_modules/, /test_resources/ ],
      include: [ path.resolve(__dirname, 'src') ],
      use: {
        loader: "babel-loader",
        options: {
          presets: [
            "@babel/preset-env",
            "@babel/preset-react",
            "@babel/preset-typescript"
          ]
        }
      }
    }, {
      test: /\.css$/i,
      use: [ {
        loader: "style-loader"
      }, {
        loader: "css-loader",
        options: {
          sourceMap: true
        }
      } ]
    }, {
        test: /\.(png|jpe?g|gif|svg)$/i,
        type: 'asset/resource'
    } ]
  },
  devtool: 'inline-source-map',
  devServer: {
    open: false,
    host: '0.0.0.0',
    port: 4001,
    devMiddleware: {
       writeToDisk: true,
    }
  },
  stats: 'errors-only'
  }
}
