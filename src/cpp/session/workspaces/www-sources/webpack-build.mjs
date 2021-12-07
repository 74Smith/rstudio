import config from './webpack.config.js'
import Webpack from 'webpack'

let mode = 'production'

const indexOfMode = process.argv.findIndex(arg => arg === '--mode')
if (indexOfMode > -1 && process.argv.length > indexOfMode + 1) {
  switch(process.argv[indexOfMode + 1]) {
  case 'production':
  case 'development':
    mode = process.argv[indexOfMode + 1]
  }
}

console.dir(mode)

console.log('packing rsw homepage...')

Webpack(config(process.env, { mode }), () => {
  // do nothing
  console.log('done packing rsw homepage')
})


