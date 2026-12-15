(() => {
  'use strict';
  const $ = id => document.getElementById(id);
  const isLocalServer = ['localhost', '127.0.0.1'].includes(location.hostname);
  $('execution-model-title').textContent = isLocalServer ? 'Local by design' : 'Cloud compiler';
  $('execution-model-subtitle').textContent = isLocalServer ? 'Code runs on your machine, not in the cloud.' : 'Source is sent to Vercel to be checked by the C compiler.';
  const editor = $('source-input');
  const highlight = $('highlight-layer');
  const gutter = $('line-numbers');
  const outputText = $('output-text');
  const outputBody = $('output-body');
  const emptyState = $('empty-state');
  const compileButton = $('compile-button');
  const stageLabels = {
    check: ['Validate code', 'validation', 'txt'],
    tokens: ['Lexical analysis', 'tokens', 'txt'],
    ast: ['Syntax analysis', 'ast', 'txt'],
    symbols: ['Semantic analysis', 'symbols', 'txt'],
    ir: ['Student IR', 'ir', 'txt'],
    llvm: ['LLVM IR', 'llvm', 'll'],
    assembly: ['Assembly generation', 'assembly', 's']
  };
  const fallback = `int main(void) {\n    int sum = 0;\n    int touched = 0;\n    for (int i = 1; i <= 5; i = i + 1) {\n        if (i == 3) continue;\n        sum = sum + i;\n    }\n    if (0 && (touched = 1)) return 1;\n    if (sum != 12) return 1;\n    return 0;\n}\n`;
  let stage = sessionStorage.getItem('cminor-stage') || 'check';
  if (!stageLabels[stage]) stage = 'check';
  let baseExample = '';
  let lastOutput = '';
  let lastStatus = '';
  let toastTimer;
  let isRunning = false;
  let backendAvailable = false;

  const escapeHTML = input => input.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;').replace(/'/g, '&#39;');
  const syntaxPattern = /(\/\/[^\n]*|\/\*[\s\S]*?\*\/|\b(?:int|void|return|if|else|while|for|break|continue)\b|\b\d+\b|\b[A-Za-z_][A-Za-z0-9_]*(?=\s*\()|(?:&&|\|\||==|!=|<=|>=|[+*/%!=<>-]))/g;
  function highlightSource(source) {
    let html = '';
    let previous = 0;
    for (const match of source.matchAll(syntaxPattern)) {
      html += escapeHTML(source.slice(previous, match.index));
      const token = match[0];
      const type = token.startsWith('//') || token.startsWith('/*') ? 'comment'
        : /^(int|void)$/.test(token) ? 'type'
        : /^(return|if|else|while|for|break|continue)$/.test(token) ? 'keyword'
        : /^\d/.test(token) ? 'number'
        : /^[A-Za-z_]/.test(token) ? 'function' : 'operator';
      html += `<span class="tok-${type}">${escapeHTML(token)}</span>`;
      previous = match.index + token.length;
    }
    html += escapeHTML(source.slice(previous));
    highlight.innerHTML = html + '\n';
  }
  function updateEditor() {
    const source = editor.value;
    highlightSource(source);
    const count = source.split('\n').length;
    gutter.textContent = Array.from({length: count}, (_, i) => i + 1).join('\n');
    $('editor-size').textContent = `${count} lines · ${source.length} chars`;
    $('modified-indicator').hidden = source === baseExample;
    updateCursor();
    syncScroll();
  }
  function updateCursor() {
    const before = editor.value.slice(0, editor.selectionStart);
    const line = before.split('\n');
    $('editor-position').textContent = `Ln ${line.length}, Col ${line[line.length - 1].length + 1}`;
  }
  function syncScroll() {
    highlight.scrollTop = editor.scrollTop;
    highlight.scrollLeft = editor.scrollLeft;
    gutter.scrollTop = editor.scrollTop;
  }
  function toast(message) {
    const element = $('toast');
    element.textContent = message;
    element.classList.add('visible');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => element.classList.remove('visible'), 2500);
  }
  function selectStage(next) {
    if (!stageLabels[next] || isRunning) return;
    const stageChanged = stage !== next;
    stage = next;
    if (stageChanged) {
      lastOutput = '';
      lastStatus = '';
      emptyState.hidden = false;
      outputText.hidden = true;
      outputBody.classList.remove('error-output');
      const badge = $('result-badge');
      badge.className = 'result-badge idle';
      badge.textContent = 'READY';
      $('runtime-display').textContent = '— ms';
      $('output-footer-label').textContent = 'Awaiting compilation';
      $('result-time').textContent = '—';
    }
    sessionStorage.setItem('cminor-stage', stage);
    for (const btn of document.querySelectorAll('[data-stage]')) {
      btn.classList.toggle('selected', btn.dataset.stage === stage);
      btn.setAttribute('aria-current', btn.dataset.stage === stage ? 'step' : 'false');
    }
    $('stage-heading').textContent = stageLabels[stage][0];
    $('compile-button-label').textContent = stage === 'check' ? 'Run validation' : stage === 'assembly' ? 'Generate assembly' : `Run ${stageLabels[stage][1]}`;
    if (stage === 'assembly' && !backendAvailable) toast('Assembly requires LLVM llc (Linux x86-64).');
  }
  function setResult(text, ok, elapsed, exitCode, truncated) {
    lastOutput = text || (ok ? 'Completed successfully. No output generated.' : 'No compiler output returned.');
    lastStatus = stage;
    emptyState.hidden = true;
    outputText.hidden = false;
    outputText.textContent = lastOutput;
    outputBody.classList.toggle('error-output', !ok);
    outputBody.scrollTop = 0;
    const badge = $('result-badge');
    badge.className = `result-badge ${ok ? 'success' : 'failure'}`;
    badge.textContent = ok ? 'SUCCESS' : 'ERROR';
    $('runtime-display').textContent = `${elapsed} ms`;
    $('output-footer-label').textContent = ok ? `Completed ${stageLabels[stage][0].toLowerCase()}` : `Failed · exit ${exitCode}`;
    $('result-time').textContent = truncated ? 'Output truncated' : new Date().toLocaleTimeString([], {hour: '2-digit', minute: '2-digit'});
  }
  async function runCompiler() {
    if (isRunning) return;
    if (!editor.value.trim()) return toast('Write a C Minor program first.');
    isRunning = true;
    compileButton.disabled = true;
    $('compile-button-label').textContent = 'Compiling...';
    $('result-badge').textContent = 'RUNNING';
    $('result-badge').className = 'result-badge running';
    $('output-footer-label').textContent = `Executing ${stageLabels[stage][0].toLowerCase()}...`;
    const requestedStage = stage;
    const start = performance.now();
    try {
      const response = await fetch(`/api/compile?stage=${encodeURIComponent(requestedStage)}`, {
        method: 'POST', headers: {'Content-Type': 'text/plain; charset=utf-8'}, body: editor.value,
        signal: AbortSignal.timeout(12000)
      });
      const result = await response.json();
      setResult(result.output, response.ok && result.ok, result.elapsed_ms ?? Math.round(performance.now() - start), result.exit_code ?? '?', result.truncated);
      if (!response.ok) toast(result.error || 'Compilation failed.');
    } catch (err) {
      const instructions = isLocalServer
        ? 'Start the local compiler with: make ui && ./webui'
        : 'The hosted compiler API is unavailable. Check the Vercel Functions logs and build settings.';
      setResult(`Cannot reach the compiler server.\n\n${err.message}\n\n${instructions}`, false, Math.round(performance.now()-start), '—', false);
      toast('Could not connect to the compiler server.');
    } finally {
      isRunning = false;
      compileButton.disabled = false;
      selectStage(requestedStage);
    }
  }
  async function loadExample(name, quiet = false) {
    try {
      const response = await fetch(`/api/example?name=${encodeURIComponent(name)}`);
      if (!response.ok) throw new Error('Example could not be loaded');
      const source = await response.text();
      baseExample = source;
      editor.value = source;
      editor.scrollTop = 0;
      editor.scrollLeft = 0;
      sessionStorage.removeItem('cminor-source');
      updateEditor();
      if (!quiet) toast('Example loaded into the editor.');
    } catch (e) {
      if (quiet) {
        baseExample = fallback;
        editor.value = fallback;
        updateEditor();
      } else toast(e.message);
    }
  }
  function download(name, data, mime = 'text/plain') {
    const link = document.createElement('a');
    const url = URL.createObjectURL(new Blob([data], {type: mime}));
    link.href = url;
    link.download = name;
    document.body.appendChild(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 500);
  }
  async function copyOutput() {
    if (!lastOutput) return toast('Run the compiler to create output first.');
    try { await navigator.clipboard.writeText(lastOutput); toast('Compiler output copied.'); }
    catch (_) { toast('Clipboard unavailable; select and copy the output manually.'); }
  }
  async function checkHealth() {
    try {
      const response = await fetch('/api/health', {cache:'no-store'});
      const data = await response.json();
      if (!response.ok || !data.ok) throw new Error('Server unavailable');
      backendAvailable = !!data.backend_available;
      const element = $('connection-status');
      element.classList.add('online');
      element.classList.remove('offline');
      element.querySelector('span').textContent = 'Compiler online';
      element.title = backendAvailable ? 'C compiler and LLVM llc available' : 'C compiler available; LLVM llc not found';
    } catch (_) {
      const element = $('connection-status');
      element.classList.add('offline');
      element.querySelector('span').textContent = 'Offline';
      element.title = 'Start the local C web server with ./webui';
    }
  }

  document.querySelectorAll('[data-stage]').forEach(button => button.addEventListener('click', () => {
    selectStage(button.dataset.stage);
    if (window.innerWidth <= 800) $('sidebar').classList.remove('open');
  }));
  editor.addEventListener('input', () => {
    updateEditor();
    sessionStorage.setItem('cminor-source', editor.value);
  });
  editor.addEventListener('scroll', syncScroll);
  editor.addEventListener('click', updateCursor);
  editor.addEventListener('keyup', updateCursor);
  editor.addEventListener('keydown', event => {
    if (event.key === 'Tab') {
      event.preventDefault();
      const start = editor.selectionStart, end = editor.selectionEnd;
      editor.setRangeText('    ', start, end, 'end');
      editor.dispatchEvent(new Event('input'));
    }
  });
  $('sample-picker').addEventListener('change', event => loadExample(event.target.value));
  $('reset-source').addEventListener('click', () => {
    editor.value = baseExample || fallback;
    sessionStorage.removeItem('cminor-source');
    updateEditor();
    toast('Editor reset to the selected example.');
  });
  $('compile-button').addEventListener('click', runCompiler);
  $('copy-output').addEventListener('click', copyOutput);
  $('download-source').addEventListener('click', () => download('main.cm', editor.value));
  $('download-output').addEventListener('click', () => {
    if (!lastOutput) return toast('Nothing to export yet.');
    download(`cminor-${lastStatus}.${stageLabels[lastStatus][2]}`, lastOutput);
    toast('Output downloaded.');
  });
  $('menu-toggle').addEventListener('click', () => $('sidebar').classList.toggle('open'));
  document.addEventListener('keydown', event => {
    if ((event.metaKey || event.ctrlKey) && event.key === 'Enter') {
      event.preventDefault();
      runCompiler();
    }
    if (event.key === 'Escape') $('sidebar').classList.remove('open');
  });
  const isMac = /Mac|iPhone|iPad/.test(navigator.platform);
  $('run-shortcut').textContent = isMac ? '⌘ ↵' : 'Ctrl ↵';
  document.querySelectorAll('.empty-hint kbd')[0].textContent = isMac ? '⌘' : 'Ctrl';
  selectStage(stage);
  const saved = sessionStorage.getItem('cminor-source');
  loadExample($('sample-picker').value, true).then(() => {
    if (saved !== null) {
      editor.value = saved;
      updateEditor();
    }
  });
  checkHealth();
})();
