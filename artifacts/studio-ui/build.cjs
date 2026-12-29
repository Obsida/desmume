// Bundle the editable mockup into one offline HTML file, using only Node's standard library.
const fs = require('node:fs');
const path = require('node:path');
const read = (file, encoding = 'utf8') => fs.readFileSync(path.join(__dirname, file), encoding);
const output = path.join(__dirname, '..', 'DeSmuME-Studio.html');
const page = read('index.html')
  .replace(/<link rel="stylesheet" href="([\w.-]+)">/g, (_, file) => '<style>\n' + read(file) + '</style>')
  .replace(/<script src="([\w.-]+)"><\/script>/g, (_, file) => '<script>\n' + read(file) + '</script>')
  .replace("url('windvale.png')", 'none')
  .replace('</head>', () => '<script id="embedded-art" type="application/octet-stream">' +
    read('windvale.png', 'base64') + '</script>\n</head>');

fs.writeFileSync(output, page);
console.log(output);
