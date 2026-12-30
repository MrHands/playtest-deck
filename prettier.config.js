/** @type {import("prettier").Config} */
const config = {
	useTabs: true,
	singleQuote: true,
	trailingComma: 'es5',
	printWidth: 100,
	// Explicit so Windows checkouts agree: .gitattributes checks text files out with LF.
	endOfLine: 'lf',
	overrides: [
		// rewrap prose to printWidth; Markdown otherwise keeps its line breaks as written
		{ files: '*.md', options: { proseWrap: 'always' } },
	],
};

module.exports = config;
