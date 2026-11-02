(() => {
  'use strict';

  const stage = document.getElementById('stage');
  const frame = document.getElementById('display-frame');
  const caption = document.getElementById('screen-caption');
  const jumpButtons = [...document.querySelectorAll('[data-jump]')];
  const screenNames = {
    inicio: 'Tela inicial', modos: 'Seleção de modos', circuitos: 'Seleção de circuitos',
    carros: 'Seleção de carros', opcoes: 'Opções', confirmar: 'Confirmar sessão',
  };
  const modes = [
    { name: 'Treino livre', short: 'Treino', copy: 'Pista aberta para conhecer o traçado e acertar o ritmo.', metric: '∞', metricLabel: 'voltas livres' },
    { name: 'Time Attack', short: 'Contra o tempo', copy: 'Três voltas para melhorar sua marca. O cronômetro é o adversário.', metric: '03', metricLabel: 'voltas configuradas' },
    { name: 'Auto Lap', short: 'Pilotagem automática', copy: 'Carros guiados pelo caminho da pista. A câmera acompanha a sessão.', metric: 'AI', metricLabel: 'carros na pista' },
    { name: 'Corrida', short: 'Em desenvolvimento', copy: 'Modo de corrida ainda não disponível nesta versão do jogo.', metric: '—', metricLabel: 'indisponível', disabled: true },
  ];
  const state = {
    screen: screenNames[location.hash.slice(1)] ? location.hash.slice(1) : 'inicio',
    homeIndex: 0,
    modeIndex: 1,
    optionIndex: 0,
    options: { laps: 3, minimap: true, sound: true, telemetry: false },
  };
  history.replaceState({ interlagosPrototype: true, previous: null }, '', `#${state.screen}`);
  const optionItems = [
    { key: 'laps', name: 'Voltas · Time Attack', values: [1, 2, 3, 5, 10], show: value => `${String(value).padStart(2, '0')} voltas` },
    { key: 'minimap', name: 'Minimapa', values: [true, false], show: value => value ? 'Ligado' : 'Desligado' },
    { key: 'sound', name: 'Som', values: [true, false], show: value => value ? 'Ligado' : 'Desligado' },
    { key: 'telemetry', name: 'Telemetria de teste', values: [false, true], show: value => value ? 'Visível' : 'Oculta' },
  ];

  function shell(screen, content, title, progress = '') {
    const isHome = screen === 'inicio';
    const back = screen === 'opcoes' || screen === 'modos' ? 'INÍCIO' :
      screen === 'circuitos' ? 'MODOS' : screen === 'carros' ? 'CIRCUITOS' : 'CARROS';
    return `<section class="screen screen-${screen === 'circuitos' ? 'circuits' : screen === 'carros' ? 'car' : screen === 'inicio' ? 'home' : screen}" aria-label="${screenNames[screen]}">
      <div class="stage-brand"><span class="brand-glyph">IR</span><span class="brand-divider"></span><span>INTERLAGOS RACING</span><span class="stage-id">PROTÓTIPO / 01</span></div>
      <div class="stage-rule"></div>
      ${title ? `<h1 class="stage-heading${title.length > 20 ? ' stage-heading--small' : ''}">${title}</h1>` : ''}
      ${content}
      <div class="stage-footer">
        ${isHome ? `<span class="control-hint"><span class="control-key">↑↓</span> ESCOLHER</span><button type="button" class="control-hint" data-action="advance"><span class="control-key">A</span> ABRIR</button>` :
          `<button type="button" class="control-hint" data-action="back"><span class="control-key control-key--red">B</span> ${back}</button><button type="button" class="control-hint" data-action="advance"><span class="control-key">A</span> ${screen === 'opcoes' ? 'ALTERAR' : screen === 'confirmar' ? 'INICIAR' : 'AVANÇAR'}</button>`}
        <span class="spacer"></span><span class="screen-progress">${progress}</span>
      </div>
    </section>`;
  }

  function home() {
    return shell('inicio', `
      <div class="home-lights" aria-hidden="true"><i></i><i></i><i></i><i></i><i></i></div>
      <h1 class="home-title"><span>INTERLAGOS</span><span>RACING</span></h1>
      <p class="home-sub">Da luz verde ao último metro.</p>
      <div class="home-actions" role="group" aria-label="Menu inicial">
        ${['JOGAR', 'OPÇÕES'].map((name, index) => `<button class="home-action${state.homeIndex === index ? ' is-selected' : ''}" type="button" data-action="home" data-index="${index}" ${state.homeIndex === index ? 'aria-current="true"' : ''}>${name}</button>`).join('')}
      </div>
      <div class="home-map" aria-hidden="true"><img src="assets/interlagos-map.png" alt=""></div>
      <span class="home-number">SÃO PAULO · BRASIL</span>`, '', '');
  }

  function modeScreen() {
    const chosen = modes[state.modeIndex];
    const description = state.modeIndex === 1
      ? `${state.options.laps} ${state.options.laps === 1 ? 'volta' : 'voltas'} para melhorar sua marca. O cronômetro é o adversário.`
      : chosen.copy;
    return shell('modos', `
      <div class="menu-list" role="group" aria-label="Modos de jogo">
        ${modes.map((mode, index) => `<button type="button" class="menu-row${state.modeIndex === index ? ' is-selected' : ''}" data-action="mode" data-index="${index}" ${mode.disabled ? 'disabled aria-disabled="true"' : ''} ${state.modeIndex === index ? 'aria-current="true"' : ''}><span class="row-index">${String(index + 1).padStart(2, '0')}</span><span>${mode.name}</span></button>`).join('')}
      </div>
      <p class="list-caption">Novos modos serão adicionados.</p>
      <div class="mode-detail"><div class="detail-top">${chosen.short}</div><h2 class="detail-title">${chosen.name}</h2><p class="detail-copy">${description}</p><div class="detail-meter"><b>${state.modeIndex === 1 ? String(state.options.laps).padStart(2, '0') : chosen.metric}</b><small>${chosen.metricLabel}</small></div></div>`, 'ESCOLHA O MODO', '1 / 3');
  }

  function circuitScreen() {
    return shell('circuitos', `
      <div class="circuit-meta"><span class="eyeline">CIRCUITO DISPONÍVEL</span><strong>INTERLAGOS</strong><div class="location">SÃO PAULO · BRASIL</div><div class="circuit-rule"></div><div class="circuit-status">Traçado único nesta versão.<br>Seleção pronta para mais pistas.</div><span class="circuit-count">01 <small>/ 01 CIRCUITO</small></span></div>
      <div class="circuit-map-wrap"><img src="assets/interlagos-map.png" alt="Mapa do Autódromo de Interlagos"><span class="map-tag">SELECIONADO</span></div>`, 'ESCOLHA O CIRCUITO', '2 / 3');
  }

  function carScreen() {
    return shell('carros', `
      <div class="car-data"><div class="car-counter">CARRO 01 / 01</div><h2>CARRO 1</h2><div class="subline">MONOPOSTO · CSEL.NYA</div><div class="select-chip">SELECIONADO</div><p class="car-footnote">Sem texturas. Cores ilustrativas.<br>← → gira o modelo.</p></div>
      <div class="car-showcase"><div class="car-platform"></div><canvas class="car-canvas" id="car-canvas" width="320" height="256" aria-label="Prévia giratória da geometria CSEL sem texturas e com cores ilustrativas"></canvas><span class="model-tag">GEOMETRIA CSEL</span><span class="model-caption">PRÉVIA 3D · NÃO FINAL</span></div>`, 'ESCOLHA O CARRO', '3 / 3');
  }

  function optionsScreen() {
    return shell('opcoes', `
      <div class="options-list" role="group" aria-label="Opções do protótipo">
        ${optionItems.map((item, index) => `<button type="button" class="option-row${state.optionIndex === index ? ' is-selected' : ''}" data-action="option" data-index="${index}" ${state.optionIndex === index ? 'aria-current="true"' : ''}><span class="option-name">${item.name}</span><span class="option-value">${item.show(state.options[item.key])}</span><span class="option-arrow" aria-hidden="true">›</span></button>`).join('')}
      </div>
      <p class="option-note"><strong>DEMONSTRAÇÃO</strong> · Estas opções não alteram o jogo.</p>`, 'OPÇÕES', 'LOCAL');
  }

  function confirmScreen() {
    const selectedMode = modes[state.modeIndex];
    return shell('confirmar', `
      <div class="confirm-summary"><div class="summary-main"><span>SESSÃO ESCOLHIDA</span><strong>${selectedMode.name}</strong></div><div class="summary-cell"><span>PISTA</span><strong>INTERLAGOS</strong></div><div class="summary-cell"><span>CARRO</span><strong>CARRO 1</strong></div><div class="summary-cell"><span>VOLTAS</span><strong>${state.modeIndex === 1 ? state.options.laps : 'LIVRES'}</strong></div><div class="summary-cell"><span>STATUS</span><strong>PRONTO</strong></div></div>
      <button type="button" class="confirm-action" data-action="launch">INICIAR SESSÃO</button>`, 'PRONTO PARA A PISTA', 'CONFIRMAR');
  }

  const templates = { inicio: home, modos: modeScreen, circuitos: circuitScreen, carros: carScreen, opcoes: optionsScreen, confirmar: confirmScreen };
  function fitStage() {
    const scale = Math.min(frame.clientWidth / 320, frame.clientHeight / 240);
    stage.style.transform = `scale(${scale})`;
  }

  function render() {
    stage.innerHTML = templates[state.screen]();
    stage.setAttribute('aria-label', screenNames[state.screen]);
    caption.textContent = screenNames[state.screen];
    for (const button of jumpButtons) {
      if (button.dataset.jump === state.screen) button.setAttribute('aria-current', 'page');
      else button.removeAttribute('aria-current');
    }
    fitStage();
    if (state.screen === 'carros') drawCar(performance.now());
  }

  function navigate(screen, replace = false) {
    if (!templates[screen]) return;
    const previous = state.screen;
    state.screen = screen;
    if (location.hash !== `#${screen}`) {
      const method = replace ? 'replaceState' : 'pushState';
      history[method]({ interlagosPrototype: true, previous }, '', `#${screen}`);
    }
    render();
  }

  function back() {
    const target = { modos: 'inicio', circuitos: 'modos', carros: 'circuitos', confirmar: 'carros', opcoes: 'inicio' }[state.screen] || 'inicio';
    if (history.state?.interlagosPrototype && history.state.previous === target) history.back();
    else navigate(target, true);
  }

  function advance() {
    if (state.screen === 'inicio') {
      const target = state.homeIndex === 0 ? 'modos' : 'opcoes';
      if (target === 'modos' && !matchMedia('(prefers-reduced-motion: reduce)').matches) {
        const screen = stage.querySelector('.screen-home');
        screen.classList.add('is-launching');
        setTimeout(() => { if (state.screen === 'inicio') navigate('modos'); }, 600);
      } else navigate(target);
    } else if (state.screen === 'modos') {
      if (!modes[state.modeIndex].disabled) navigate('circuitos');
    } else if (state.screen === 'circuitos') navigate('carros');
    else if (state.screen === 'carros') navigate('confirmar');
    else if (state.screen === 'opcoes') changeOption(1);
    else if (state.screen === 'confirmar') showToast('Protótipo: a sessão do jogo ainda não é iniciada por esta página.');
  }

  function changeOption(direction) {
    const item = optionItems[state.optionIndex];
    const current = item.values.findIndex(value => value === state.options[item.key]);
    state.options[item.key] = item.values[(current + direction + item.values.length) % item.values.length];
    render();
  }

  function showToast(message) {
    stage.querySelector('.prototype-toast')?.remove();
    const note = document.createElement('div');
    note.className = 'prototype-toast';
    note.role = 'status';
    note.textContent = message;
    stage.querySelector('.screen').append(note);
    setTimeout(() => note.remove(), 3200);
  }

  stage.addEventListener('click', event => {
    const button = event.target.closest('button[data-action]');
    if (!button) return;
    const index = Number(button.dataset.index);
    if (button.dataset.action === 'home') { state.homeIndex = index; render(); advance(); }
    if (button.dataset.action === 'mode') { state.modeIndex = index; render(); }
    if (button.dataset.action === 'option') { state.optionIndex = index; changeOption(1); }
    if (button.dataset.action === 'launch') advance();
    if (button.dataset.action === 'back') back();
    if (button.dataset.action === 'advance') advance();
  });
  for (const button of jumpButtons) button.addEventListener('click', () => navigate(button.dataset.jump));
  const syncFromHistory = () => {
    state.screen = screenNames[location.hash.slice(1)] ? location.hash.slice(1) : 'inicio';
    render();
  };
  addEventListener('hashchange', syncFromHistory);
  addEventListener('popstate', syncFromHistory);
  addEventListener('resize', fitStage);
  if (window.ResizeObserver) new ResizeObserver(fitStage).observe(frame);
  document.addEventListener('keydown', event => {
    if (event.altKey || event.ctrlKey || event.metaKey || document.activeElement?.closest('[data-jump]') || ['INPUT', 'TEXTAREA'].includes(document.activeElement?.tagName)) return;
    const key = event.key.toLowerCase();
    if (['arrowup', 'arrowdown', 'arrowleft', 'arrowright', 'enter', 'escape', 'a', 'b'].includes(key)) event.preventDefault();
    if (key === 'escape' || key === 'b') { back(); return; }
    if (key === 'enter' || key === 'a') { advance(); return; }
    if (key === 'arrowup' || key === 'arrowdown') {
      const step = key === 'arrowdown' ? 1 : -1;
      if (state.screen === 'inicio') state.homeIndex = (state.homeIndex + step + 2) % 2;
      if (state.screen === 'modos') state.modeIndex = (state.modeIndex + step + modes.length) % modes.length;
      if (state.screen === 'opcoes') state.optionIndex = (state.optionIndex + step + optionItems.length) % optionItems.length;
      render();
    }
    if (key === 'arrowleft' || key === 'arrowright') {
      const step = key === 'arrowright' ? 1 : -1;
      if (state.screen === 'opcoes') changeOption(step);
      if (state.screen === 'carros') { carAngleOffset += step * .22; drawCar(performance.now()); }
    }
  });

  // Preview editorial do CSEL.NYA: geometria real, cor e luz aproximadas apenas para HTML.
  // O runtime do Saturn continua responsável pelas texturas, normais e VDP1.
  const model = window.INTERLAGOS_CSEL;
  let carAngleOffset = -.55;
  const reducedMotion = matchMedia('(prefers-reduced-motion: reduce)');
  function drawCar(now) {
    const canvas = document.getElementById('car-canvas');
    if (!canvas) return;
    const ctx = canvas.getContext('2d');
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    if (!model?.meshes?.length) {
      ctx.fillStyle = '#f8f7f1';
      ctx.font = '20px sans-serif';
      ctx.fillText('CSEL indisponível', 42, 130);
      return;
    }
    const angle = carAngleOffset + (reducedMotion.matches ? 0 : now * .00025);
    const sin = Math.sin(angle), cos = Math.cos(angle);
    const transform = ([x, y, z]) => {
      const zz = z - 7;
      return [x * cos - zz * sin, y, x * sin + zz * cos];
    };
    const project = ([x, y, z]) => [160 + x * 2.3, 126 + z * .8 + y * 1.6];
    const faces = [];
    model.meshes.forEach((mesh, meshIndex) => {
      const rotated = mesh.vertices.map(transform);
      mesh.faces.forEach(indices => {
        if (indices.some(index => index >= rotated.length)) return;
        const points = indices.map(index => rotated[index]);
        const screenPoints = points.map(project);
        const ab = points[1].map((value, index) => value - points[0][index]);
        const ac = points[2].map((value, index) => value - points[0][index]);
        const normal = [ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2], ab[0] * ac[1] - ab[1] * ac[0]];
        const size = Math.hypot(...normal) || 1;
        const lit = Math.max(0, Math.min(1, (normal[0] * -.35 + normal[1] * -.85 + normal[2] * -.4) / size));
        const depth = points.reduce((sum, point) => sum + point[2] - point[1] * .2, 0) / points.length;
        const centerX = points.reduce((sum, point) => sum + point[0], 0) / points.length;
        const centerZ = mesh.vertices[indices[0]][2];
        let fill;
        if (meshIndex > 0) fill = lit > .55 ? '#3d3d40' : '#111215';
        else if (Math.abs(centerX) < 7 && centerZ > 4 && centerZ < 40) fill = lit > .3 ? '#e9e9e3' : '#9d9b97';
        else if (lit > .65) fill = '#df1c2a';
        else if (lit > .35) fill = '#b71225';
        else fill = '#790d1a';
        faces.push({ screenPoints, depth, fill });
      });
    });
    faces.sort((a, b) => a.depth - b.depth);
    for (const face of faces) {
      ctx.beginPath();
      ctx.moveTo(...face.screenPoints[0]);
      for (let index = 1; index < face.screenPoints.length; index += 1) ctx.lineTo(...face.screenPoints[index]);
      ctx.closePath();
      ctx.fillStyle = face.fill;
      ctx.fill();
      ctx.strokeStyle = '#10080a39';
      ctx.lineWidth = .5;
      ctx.stroke();
    }
  }
  function animate(now) {
    if (state.screen === 'carros' && !document.hidden && !reducedMotion.matches) drawCar(now);
    requestAnimationFrame(animate);
  }
  render();
  requestAnimationFrame(animate);
})();
