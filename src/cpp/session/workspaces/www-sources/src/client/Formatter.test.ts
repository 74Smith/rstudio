import Formatter from './Formatter';

test('format timestamp to locale, both seconds and milliseconds', () => {
  // 2021/11/09 in ms
  const fixedTs = 1636490106805; 
  
  const msFormatterEN = new Formatter().formatTime(false, 'en-US');
  const msFormatterUK = new Formatter().formatTime(false, 'en-UK');

  const sFormatterEN = new Formatter().formatTime(true, 'en-US');
  const sFormatterUK = new Formatter().formatTime(true, 'en-UK');
  
  expect(msFormatterEN(fixedTs)).toBe('11/9/2021');
  expect(msFormatterUK(fixedTs)).toBe('09/11/2021');

  expect(sFormatterEN(fixedTs / 1000)).toBe('11/9/2021');
  expect(sFormatterUK(fixedTs / 1000)).toBe('09/11/2021');

});

test('fomatter "is today" check function', () => {
  // 2021/11/09 in ms
  const fixedTs = 1636490106805; 

  const nowTs = Date.now();

  const isToday = new Formatter().formatToday();

  expect(isToday(fixedTs)).toBe(false);
  expect(isToday(nowTs)).toBe(true);

});

test('format size for human-readable storage sizes', () => {
  
  const formatter = new Formatter().formatSize();
  
  expect(formatter(256)).toBe('256 B');
  expect(formatter(2048)).toBe('2 KB');
  expect(formatter(2097152)).toBe('2 MB');
  expect(formatter(2147483648)).toBe('2 GB');
  expect(formatter(2199023255552)).toBe('2 TB');
  expect(formatter(2251799813685248)).toBe('2 PB');

});

// DisplayModel already tests the formatter's "apply" function indirectly
