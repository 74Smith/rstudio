import config from './webpack.config.js'
import Webpack from 'webpack'

config.mode = 'production'

const indexOfMode = process.argv.findIndex(arg => arg === 'mode')
if (indexOfMode > -1 && process.argv.length > indexOfMode + 1) {
  switch(process.argv[indexOfMode + 1]) {
  case 'production':
  case 'development':
    config.mode = process.argv[indexOfMode + 1]
  }
}

console.dir(config.mode)

console.log('packing rsw homepage...')

Webpack(config, () => {
  // do nothing
  console.log('done packing rsw homepage')
})


