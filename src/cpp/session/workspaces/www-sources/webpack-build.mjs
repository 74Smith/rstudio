import config from './webpack.config.js'
import Webpack from 'webpack'

config.mode = 'production'

Webpack(config, () => {
  // do nothing
})


