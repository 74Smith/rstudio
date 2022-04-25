module.exports = {
  testEnvironment: 'jsdom',
  testEnvironmentOptions: {
    resources: 'usable',
    runScripts: 'dangerously'
  },
  testURL: 'http://localhost:65100/',
  moduleNameMapper: {
    '\\.(jpg|jpeg|png|gif|eot|otf|webp|svg|ttf|woff|woff2|mp4|webm|wav|mp3|m4a|aac|oga)$': '<rootDir>/src/jest-mocks/empty-file.js',
    '\\.(css|less)$': '<rootDir>/src/jest-mocks/empty-css.js'
  }
};
