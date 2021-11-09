import config from './webpack.config.js'
import Webpack from 'webpack'

config.mode = 'production'

console.log('packing rsw homepage...')

Webpack(config, () => {
  // do nothing
  console.log('done packing rsw homepage')
})


