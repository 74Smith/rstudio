const path = require('path')
const ForkTsCheckerWebpackPlugin = require('fork-ts-checker-webpack-plugin')

module.exports = {
  entry: './src/index.tsx',
  mode: 'development',
  plugins: [
    new ForkTsCheckerWebpackPlugin({
      async: false,
      eslint: {
        files: "./src/**/*"
      }
    })
    // new webpack.ProgressPlugin()
  ],
  resolve: {
    extensions: [ ".tsx", ".ts", ".js", ".jsx" ]
  },
  output: {
    path: path.resolve(__dirname, '../www-workspaces/static/'),
    clean: true
  },
  module: {
    rules: [ {
      test: /\.(ts|js)x?$/,
      exclude: /node_modules/,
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
    host: 'localhost',
    port: 4001,
    devMiddleware: {
       writeToDisk: true,
    }
  },
  stats: 'errors-only'
}
