import test from 'node:test';
import assert from 'node:assert/strict';

import {
  buildStemIndex,
  normalizeRepoPath,
  resolveWikiTarget,
  resolveMarkdownHref,
  extractWikiLinksOutsideCodeFences,
} from './preview-core.mjs';

// Keep unit fixtures small. The link checker reads the full preview manifest.
const manifestFiles = [
  'README.md',
  '2026-04-07-language-mastery-lab-generic-design.md',
  'docs/glossary/week-01-core-terms.md',
  'WIKI.md',
  'missions/week-01-project-bootstrap-and-value-semantics/README.md',
  'missions/week-02-raii-and-resource-management/README.md',
];

test('normalizeRepoPath keeps repo-relative markdown paths normalized', () => {
  assert.equal(
    normalizeRepoPath('docs/phases/../glossary/week-01-core-terms.md'),
    'docs/glossary/week-01-core-terms.md',
  );
});

test('resolveWikiTarget resolves relative mission README links from phase docs', () => {
  const stemIndex = buildStemIndex(manifestFiles);
  const resolved = resolveWikiTarget({
    currentFile: 'docs/phases/phase-a-engineering-foundation-and-object-model.md',
    targetRaw: '../../missions/week-01-project-bootstrap-and-value-semantics/README',
    stemIndex,
    knownFiles: new Set(manifestFiles),
  });

  assert.deepEqual(resolved, {
    ok: true,
    path: 'missions/week-01-project-bootstrap-and-value-semantics/README.md',
  });
});

test('resolveWikiTarget resolves sibling glossary links from phase docs', () => {
  const stemIndex = buildStemIndex(manifestFiles);
  const resolved = resolveWikiTarget({
    currentFile: 'docs/phases/phase-a-engineering-foundation-and-object-model.md',
    targetRaw: '../glossary/week-01-core-terms',
    stemIndex,
    knownFiles: new Set(manifestFiles),
  });

  assert.deepEqual(resolved, {
    ok: true,
    path: 'docs/glossary/week-01-core-terms.md',
  });
});

test('resolveWikiTarget resolves bare repo-root stem links via manifest index', () => {
  const stemIndex = buildStemIndex(manifestFiles);
  const resolved = resolveWikiTarget({
    currentFile: 'docs/superpowers/specs/2026-04-08-cpp-engineering-mastery-lab-design.md',
    targetRaw: '2026-04-07-language-mastery-lab-generic-design',
    stemIndex,
    knownFiles: new Set(manifestFiles),
  });

  assert.deepEqual(resolved, {
    ok: true,
    path: '2026-04-07-language-mastery-lab-generic-design.md',
  });
});

test('extractWikiLinksOutsideCodeFences ignores [[nodiscard]] inside fenced code', () => {
  const markdown = [
    '# Example',
    '',
    'A real link: [[../glossary/week-01-core-terms|Week 1 Core Terms]]',
    '',
    '```cpp',
    '[[nodiscard]] constexpr int size() const noexcept;',
    '```',
  ].join('\n');

  const links = extractWikiLinksOutsideCodeFences(markdown);
  assert.deepEqual(links, [
    {
      raw: '../glossary/week-01-core-terms|Week 1 Core Terms',
      target: '../glossary/week-01-core-terms',
      alias: 'Week 1 Core Terms',
    },
  ]);
});

const context = {
  currentFile: 'docs/phases/phase-a.md',
  knownFiles: new Set(manifestFiles),
  stemIndex: buildStemIndex(manifestFiles),
};

test('wiki and Markdown use the same repository root for absolute paths', () => {
  const wiki = resolveWikiTarget({ ...context, targetRaw: '/WIKI#week-2' });
  assert.deepEqual(wiki, { ok: true, path: 'WIKI.md#week-2' });
  assert.equal(resolveMarkdownHref({ ...context, href: '/WIKI.md#week-2' }), wiki.path);
  assert.equal(resolveWikiTarget({ ...context, targetRaw: '/missing' }).reason, 'missing-target');
});

test('a bare README is ambiguous while /README resolves to the project overview', () => {
  const bare = resolveWikiTarget({ ...context, targetRaw: 'README' });
  assert.equal(bare.reason, 'ambiguous-target');
  assert.deepEqual(bare.candidates, [
    'README.md',
    'missions/week-01-project-bootstrap-and-value-semantics/README.md',
    'missions/week-02-raii-and-resource-management/README.md',
  ]);
  assert.deepEqual(resolveWikiTarget({ ...context, targetRaw: '/README' }), {
    ok: true, path: 'README.md',
  });
});
