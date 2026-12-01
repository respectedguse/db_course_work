'use strict';

const view = document.querySelector('#view');
const notice = document.querySelector('#notice');
const modal = document.querySelector('#modal');
const modalBody = document.querySelector('#modal-body');
const modalForm = document.querySelector('#modal-form');
const modalFooter = document.querySelector('#modal-footer');
const modalTitle = document.querySelector('#modal-title');

function todayISO() {
  const d = new Date();
  const year = d.getFullYear();
  const month = String(d.getMonth() + 1).padStart(2, '0');
  const day = String(d.getDate()).padStart(2, '0');
  return `${year}-${month}-${day}`;
}

const pages = {
  dashboard: 'Огляд',
  transport: 'Транспорт',
  drivers: 'Водії',
  stations: 'Автостанції',
  passengers: 'Пасажири',
  routes: 'Маршрути',
  trips: 'Рейси й розклад',
  tickets: 'Квитки та бронювання',
  search: 'Пошук маршруту',
  reports: 'Звіти',
};

let currentPage = 'dashboard';
let reportMode = 'cash';

const catalogs = {
  stations: [],
  routes: [],
  transport: [],
  drivers: [],
  passengers: [],
  trips: [],
};

const directory = {
  transport: {
    title: 'Транспорт',
    endpoint: 'transport',
    desc: 'Автобуси, маршрутки та кількість місць.',
    columns: [
      ['id', 'ID'],
      ['bus_name', 'Модель'],
      ['bus_type', 'Тип'],
      ['license_plate', 'Держномер'],
      ['amount_places', 'Місць'],
    ],
    fields: [
      { key: 'bus_name', label: 'Модель автобуса', max: 100 },
      {
        key: 'bus_type',
        label: 'Тип',
        type: 'select',
        choices: [
          ['BUS', 'Автобус'],
          ['MINIBUS', 'Маршрутка'],
        ],
      },
      { key: 'license_plate', label: 'Номерний знак', max: 20 },
      { key: 'amount_places', label: 'Кількість місць', type: 'number', min: 1, max: 100 },
    ],
  },
  drivers: {
    title: 'Водії',
    endpoint: 'drivers',
    desc: 'Контактний довідник водіїв.',
    columns: [
      ['id', 'ID'],
      ['surname', 'Прізвище'],
      ['name', "Ім'я"],
    ],
    fields: [
      { key: 'surname', label: 'Прізвище', max: 100 },
      { key: 'name', label: "Ім'я", max: 100 },
    ],
  },
  stations: {
    title: 'Автостанції',
    endpoint: 'stations',
    desc: 'Пункти відправлення, прибуття та проміжні станції.',
    columns: [
      ['id', 'ID'],
      ['name', 'Назва'],
      ['address', 'Адреса'],
      ['phone', 'Телефон'],
    ],
    fields: [
      { key: 'name', label: 'Назва', max: 150 },
      { key: 'address', label: 'Адреса', max: 255 },
      { key: 'phone', label: 'Телефон (необов’язково)', max: 20, optional: true },
    ],
  },
  passengers: {
    title: 'Пасажири',
    endpoint: 'passengers',
    desc: 'Облік пасажирів, які бронюють або купують квитки.',
    columns: [
      ['id', 'ID'],
      ['surname', 'Прізвище'],
      ['name', "Ім'я"],
      ['phone', 'Телефон'],
    ],
    fields: [
      { key: 'surname', label: 'Прізвище', max: 100 },
      { key: 'name', label: "Ім'я", max: 100 },
      { key: 'phone', label: 'Номер телефону', max: 20 },
    ],
  },
};

function elem(tag, cls = '', text = null) {
  const node = document.createElement(tag);
  if (cls) node.className = cls;
  if (text !== null) node.textContent = String(text);
  return node;
}

function button(text, cls = 'secondary', onClick = null) {
  const btn = elem('button', `btn ${cls}`, text);
  btn.type = 'button';
  if (onClick) btn.addEventListener('click', onClick);
  return btn;
}

function row(...nodes) {
  const wrap = elem('div', 'header-actions');
  nodes.forEach((node) => node && wrap.append(node));
  return wrap;
}

function setNotice(text, isError = false) {
  notice.textContent = text;
  notice.hidden = !text;
  notice.classList.toggle('error', isError);
  if (text) {
    window.scrollTo({ top: 0, behavior: 'smooth' });
  }
}

async function api(path, opts = {}) {
  let response;
  try {
    response = await fetch(path, {
      cache: 'no-store',
      ...opts,
      headers: {
        ...(opts.body ? { 'Content-Type': 'application/json' } : {}),
        ...(opts.headers || {}),
      },
    });
  } catch (e) {
    throw Error('Не вдалося зв’язатися з сервером. Перевір, чи запущено BusStation --web.');
  }

  let payload;
  try {
    payload = await response.json();
  } catch (e) {
    throw Error(`Помилка відповіді сервера (HTTP ${response.status}).`);
  }

  if (!response.ok) {
    throw Error(payload.error || `Помилка HTTP ${response.status}`);
  }

  return payload.data ?? payload;
}

async function mutation(path, method, body) {
  return api(path, {
    method,
    body: body === undefined ? undefined : JSON.stringify(body),
  });
}

async function attempt(fn) {
  try {
    return await fn();
  } catch (e) {
    setNotice(e.message, true);
    const loader = view.querySelector('.loading');
    if (loader) {
      loader.textContent = 'Не вдалося завантажити дані. Перевір з’єднання і натисни «Оновити».';
    }
    console.error(e);
    return null;
  }
}

function page(title, description, actions = []) {
  view.replaceChildren();
  const head = elem('div', 'page-header');
  const copy = elem('div');
  copy.append(
    elem('div', 'eyebrow', 'Автостанція'),
    elem('h1', '', title),
    elem('p', '', description)
  );
  head.append(copy);
  if (actions.length) {
    head.append(row(...actions));
  }
  view.append(head);
  return view;
}

function panel(title, subtitle = '') {
  const card = elem('section', 'card');
  const head = elem('div', 'panel-head');
  head.append(elem('h2', '', title));
  if (subtitle) {
    head.append(elem('span', '', subtitle));
  }
  card.append(head);
  return card;
}

function routeLabel(number) {
  const route = catalogs.routes.find((r) => String(r.number_route) === String(number));
  return route
    ? `${number} · ${route.departure} → ${route.arrival}`
    : String(number ?? '—');
}

function cellText(item, key, format) {
  const raw = item[key];
  if (raw === undefined || raw === null) return '—';
  if (format === 'route') return routeLabel(raw);
  if (format === 'status') {
    return raw === 'BOOKED' ? 'Бронь' : raw === 'SOLD' ? 'Продано' : 'Скасовано';
  }
  return String(raw);
}

// Locale-aware sorting; numbers, monetary amounts and dates retain their natural order.
const ukrainianSort = new Intl.Collator('uk-UA', { numeric: true, sensitivity: 'base' });
function compareCells(left, right, key, format) {
  const a = left[key];
  const b = right[key];
  if (a == null && b == null) return 0;
  if (a == null) return 1;
  if (b == null) return -1;
  const normalizeNumber = (v) => String(v).trim().replace(',', '.').replace(/%$/, '');
  const aa = normalizeNumber(a);
  const bb = normalizeNumber(b);
  if (/^-?\d+(?:\.\d+)?$/.test(aa) && /^-?\d+(?:\.\d+)?$/.test(bb)) {
    return Number(aa) - Number(bb);
  }
  return ukrainianSort.compare(cellText(left, key, format), cellText(right, key, format));
}

function renderTable(target, columns, rows, actions = () => []) {
  const wrap = elem('div', 'table-wrap');
  if (!rows || !rows.length) {
    wrap.append(elem('div', 'empty', 'Записів не знайдено.'));
    target.append(wrap);
    return;
  }

  const table = elem('table');
  const thead = elem('thead');
  const headRow = elem('tr');
  const tbody = elem('tbody');
  const hasActions = rows.some((item) => actions(item).length > 0);
  // Store the last selection on the table container so filtering retains the sort order.
  let sortKey = target.dataset.sortKey || null;
  let sortDirection = target.dataset.sortDirection || 'asc';
  if (sortKey && !columns.some((col) => col[0] === sortKey)) {
    sortKey = null;
  }
  const headers = [];

  function renderRows() {
    const sorted = [...rows];
    if (sortKey) {
      const column = columns.find((c) => c[0] === sortKey);
      const format = column?.[2];
      sorted.sort((a, b) => {
        const result = compareCells(a, b, sortKey, format);
        return sortDirection === 'asc' ? result : -result;
      });
    }
    headers.forEach(({ th, key, icon }) => {
      const selected = key === sortKey;
      th.setAttribute('aria-sort', selected ? (sortDirection === 'asc' ? 'ascending' : 'descending') : 'none');
      icon.textContent = selected ? (sortDirection === 'asc' ? '↑' : '↓') : '↕';
    });
    tbody.replaceChildren();
    for (const item of sorted) {
      const tr = elem('tr');
      for (const [key, , format] of columns) {
        const td = elem('td');
        if (format === 'status') {
          td.append(elem('span', `badge ${item[key]}`, cellText(item, key, format)));
        } else {
          td.append(elem('span', format === 'mono' ? 'mono' : '', cellText(item, key, format)));
        }
        tr.append(td);
      }
      if (hasActions) {
        const td = elem('td', 'actions');
        actions(item).forEach(([label, cls, callback]) => {
          td.append(button(label, `small ${cls}`, callback));
        });
        tr.append(td);
      }
      tbody.append(tr);
    }
  }

  for (const [key, label] of columns) {
    const th = elem('th', 'sortable-column');
    const sortButton = elem('button', 'sort-button');
    sortButton.type = 'button';
    sortButton.title = `Сортувати за стовпцем «${label}»`;
    sortButton.append(elem('span', '', label));
    const icon = elem('span', 'sort-icon', '↕');
    icon.setAttribute('aria-hidden', 'true');
    sortButton.append(icon);
    sortButton.addEventListener('click', () => {
      sortDirection = sortKey === key && sortDirection === 'asc' ? 'desc' : 'asc';
      sortKey = key;
      target.dataset.sortKey = sortKey;
      target.dataset.sortDirection = sortDirection;
      renderRows();
    });
    th.append(sortButton);
    headers.push({ th, key, icon });
    headRow.append(th);
  }
  if (hasActions) headRow.append(elem('th', 'actions', 'Дії'));
  thead.append(headRow);
  table.append(thead, tbody);
  renderRows();
  wrap.append(table);
  target.append(wrap);
}

function field(spec, value = '') {
  const outer = elem('div', 'field');
  const lab = elem('label', '', spec.label);
  const id = `field-${spec.key}`;
  lab.htmlFor = id;

  let ctrl;
  if (spec.type === 'select') {
    ctrl = elem('select');
    for (const [val, label] of spec.choices || []) {
      const op = elem('option', '', label);
      op.value = String(val);
      ctrl.append(op);
    }
  } else {
    ctrl = elem('input');
    ctrl.type = spec.type || 'text';
    if (spec.max) ctrl.maxLength = spec.type === 'number' ? 524288 : spec.max;
    if (spec.min !== undefined) ctrl.min = spec.min;
    if (spec.max !== undefined && spec.type === 'number') ctrl.max = spec.max;
    if (spec.type === 'number') ctrl.step = spec.step || '1';
    if (spec.type === 'date') ctrl.maxLength = 10;
    if (spec.type === 'time') ctrl.step = 60;
    if (spec.placeholder) ctrl.placeholder = spec.placeholder;
  }

  ctrl.id = id;
  ctrl.name = spec.key;
  ctrl.required = !spec.optional;
  ctrl.value = value ?? '';

  outer.append(lab, ctrl);
  return { outer, ctrl };
}

function prepareModal(title) {
  modalTitle.textContent = title;
  modalBody.replaceChildren();
  modalFooter.replaceChildren();
  modalForm.onsubmit = null;
  return modalBody;
}

function modalError(msg) {
  let box = modalBody.querySelector('.modal-error');
  if (!box) {
    box = elem('div', 'notice error modal-error');
    modalBody.prepend(box);
  }
  box.textContent = msg;
}

function submitModal(onSubmit, submitLabel = 'Зберегти') {
  modalFooter.append(button('Скасувати', 'secondary', () => modal.close()));
  const action = elem('button', 'btn primary', submitLabel);
  action.type = 'submit';
  modalFooter.append(action);

  modalForm.onsubmit = async (e) => {
    e.preventDefault();
    if (!modalForm.reportValidity()) return;
    action.disabled = true;
    try {
      await onSubmit();
      modal.close();
      setNotice('Зміни збережено.');
      await renderPage();
    } catch (err) {
      modalError(err.message);
    } finally {
      action.disabled = false;
    }
  };

  modal.showModal();
}

function openForm(title, fields, values, onSubmit) {
  prepareModal(title);
  const grid = elem('div', 'grid2');
  const controls = {};

  for (const spec of fields) {
    const f = field(spec, values?.[spec.key]);
    grid.append(f.outer);
    controls[spec.key] = f.ctrl;
  }

  modalBody.append(grid);
  submitModal(() =>
    onSubmit(
      Object.fromEntries(
        fields.map((s) => [
          s.key,
          s.type === 'number' ? Number(controls[s.key].value) : controls[s.key].value,
        ])
      )
    )
  );
}

function confirmDelete(label, fn) {
  if (!confirm(`Видалити ${label}? Цю дію неможливо скасувати.`)) return;
  attempt(async () => {
    await fn();
    setNotice('Запис видалено.');
    await renderPage();
  });
}

function chooseOptions(items, label) {
  return [['', `Оберіть ${label}`], ...items.map((x) => [String(x.id), x.label])];
}

async function loadCatalogs(
  names = ['stations', 'routes', 'transport', 'drivers', 'passengers', 'trips']
) {
  // Load routes before trips, so every trip label includes its route name.
  if (names.includes('routes') && names.includes('trips')) {
    await loadCatalogs(['routes']);
    names = names.filter((name) => name !== 'routes');
  }
  await Promise.all(
    names.map(async (name) => {
      const source = await api(`/api/${name}`);
      catalogs[name] = source.map((x) => {
        let label;
        if (name === 'stations') {
          label = x.name;
        } else if (name === 'routes') {
          label = `№ ${x.number_route} · ${x.departure} → ${x.arrival}`;
        } else if (name === 'transport') {
          label = `${x.bus_name} (${x.license_plate})`;
        } else if (name === 'drivers' || name === 'passengers') {
          label = `${x.surname} ${x.name}`;
        } else {
          label = `Рейс №${x.id} · ${routeLabel(x.route_number)} · ${x.date_dispatch} ${x.time_dispatch}`;
        }
        return { ...x, label };
      });
    })
  );
}

async function showDashboard() {
  await loadCatalogs(['routes']);
  page(
    'Огляд системи',
    'Робоча панель автостанції. Дані оновлюються з MariaDB.',
    [button('Оновити', 'secondary', () => attempt(renderPage))]
  );

  const healthData = await api('/api/health');
  const counts = healthData.counts;
  const stats = elem('div', 'kpi-grid');

  [
    ['Станції', counts.stations],
    ['Маршрути', counts.routes],
    ['Рейси', counts.trips],
    ['Квитки', counts.tickets],
  ].forEach(([name, count]) => {
    const card = elem('div', 'kpi');
    card.append(
      elem('div', 'label', name),
      elem('div', 'value', count),
      elem('small', '', 'Актуальні записи в базі')
    );
    stats.append(card);
  });

  view.append(stats);

  const layout = elem('div', 'two-column');
  const tripsPanel = panel('Останні рейси', 'Найближчі та заплановані за датою');
  const trips = await api('/api/trips');

  renderTable(
    tripsPanel,
    [
      ['route_number', 'Маршрут', 'route'],
      ['date_dispatch', 'Дата'],
      ['time_dispatch', 'Час'],
      ['license_plate', 'Автобус'],
    ],
    trips.slice(-8).reverse()
  );

  const actionsPanel = panel('Швидкі дії', 'Основні операції');
  const actions = elem('div', 'quick-actions');

  [
    ['Знайти маршрут', 'search'],
    ['Оформити квиток', 'tickets'],
    ['Переглянути розклад', 'trips'],
    ['Сформувати звіт', 'reports'],
  ].forEach(([label, dest]) => {
    const btn = elem('button', '', `${label}  →`);
    btn.type = 'button';
    btn.onclick = () => navigate(dest);
    actions.append(btn);
  });

  actionsPanel.append(actions);
  layout.append(tripsPanel, actionsPanel);
  view.append(layout);
}

// Client-side passenger search: independent and combinable surname, given name, phone filters.
function filterPassengers(records, surnameQuery = '', nameQuery = '', phoneQuery = '') {
  const normalizeName = (value) => String(value ?? '')
    .normalize('NFC')
    .trim()
    .replace(/\s+/g, ' ')
    .toLocaleLowerCase('uk-UA');
  const digitsOnly = (value) => String(value ?? '').replace(/\D/g, '');

  const surname = normalizeName(surnameQuery);
  const name = normalizeName(nameQuery);
  const phoneEntered = String(phoneQuery ?? '').trim().length > 0;
  const phoneDigits = digitsOnly(phoneQuery);

  return records.filter((person) =>
    (!surname || normalizeName(person.surname).includes(surname)) &&
    (!name || normalizeName(person.name).includes(name)) &&
    (!phoneEntered || (phoneDigits.length > 0 && digitsOnly(person.phone).includes(phoneDigits)))
  );
}

async function showDirectory(kind) {
  const cfg = directory[kind];
  page(cfg.title, cfg.desc, [
    button('+ Додати запис', 'primary', () => directoryForm(kind, null)),
  ]);

  const card = panel('Усі записи', 'Створення та редагування доступні з таблиці');
  const count = elem('div', 'small-note');
  const table = elem('div');

  const actions = (r) => [
    ['Редагувати', 'secondary', () => directoryForm(kind, r)],
    [
      'Видалити',
      'danger',
      () =>
        confirmDelete(`${cfg.title.toLowerCase()} #${r.id}`, () =>
          mutation(`/api/${cfg.endpoint}/${r.id}`, 'DELETE')
        ),
    ],
  ];

  // All passenger records are already available via GET /api/passengers.
  // Searching locally allows partial matches and combined criteria without API changes.
  const records = await api(`/api/${cfg.endpoint}`);

  const displayRecords = (items) => {
    table.replaceChildren();
    renderTable(table, cfg.columns, items, actions);
    count.textContent = `${items.length} записів`;
  };

  if (kind === 'passengers') {
    const filters = elem('div', 'filters');
    const surname = field({
      key: 'filter_surname',
      label: 'Прізвище',
      optional: true,
      placeholder: 'Введіть прізвище',
    });
    const firstName = field({
      key: 'filter_name',
      label: "Ім'я",
      optional: true,
      placeholder: "Введіть ім'я",
    });
    const phone = field({
      key: 'filter_phone',
      label: 'Номер телефону',
      optional: true,
      placeholder: '+380...',
    });

    const applySearch = () => displayRecords(filterPassengers(
      records, surname.ctrl.value, firstName.ctrl.value, phone.ctrl.value
    ));
    const run = button('Знайти', 'secondary', applySearch);
    const clear = button('Скинути', 'secondary', () => {
      surname.ctrl.value = '';
      firstName.ctrl.value = '';
      phone.ctrl.value = '';
      displayRecords(records);
    });

    // Searching works as the user types, by Enter, or by clicking «Знайти».
    for (const control of [surname.ctrl, firstName.ctrl, phone.ctrl]) {
      control.addEventListener('input', applySearch);
      control.addEventListener('keydown', (event) => {
        if (event.key === 'Enter') {
          event.preventDefault();
          applySearch();
        }
      });
    }

    filters.append(surname.outer, firstName.outer, phone.outer, run, clear);
    card.append(filters);
  }

  const countWrap = elem('div', 'filters');
  countWrap.append(count);
  card.append(countWrap);

  displayRecords(records);
  card.append(table);
  view.append(card);
}

function directoryForm(kind, record) {
  const cfg = directory[kind];
  openForm(
    record ? `Редагувати · ${cfg.title}` : `Новий запис · ${cfg.title}`,
    cfg.fields,
    record,
    async (data) => {
      await mutation(
        `/api/${cfg.endpoint}${record ? `/${record.id}` : ''}`,
        record ? 'PUT' : 'POST',
        data
      );
    }
  );
}

async function showRoutes() {
  await loadCatalogs(['routes']);
  page('Маршрути', 'Напрямки та послідовність зупинок.', [
    button('+ Новий маршрут', 'primary', () => attempt(() => routeForm(null))),
  ]);

  const list = await api('/api/routes');
  const card = panel('Список маршрутів', `${list.length} маршрутів`);

  renderTable(
    card,
    [
      ['id', 'ID'],
      ['number_route', 'Маршрут', 'route'],
      ['departure', 'Звідки'],
      ['arrival', 'Куди'],
    ],
    list,
    (r) => [
      ['Зупинки', 'flat', () => attempt(() => routeStops(r))],
      ['Змінити', 'secondary', () => attempt(() => routeForm(r))],
      [
        'Видалити',
        'danger',
        () =>
          confirmDelete(`маршрут №${r.number_route}`, () =>
            mutation(`/api/routes/${r.id}`, 'DELETE')
          ),
      ],
    ]
  );

  view.append(card);
}

async function routeStops(r) {
  const stops = await api(`/api/routes/${r.id}/stops`);
  prepareModal(`Зупинки маршруту №${r.number_route}`);
  const card = elem('div', 'card');
  renderTable(
    card,
    [
      ['station_order', '№'],
      ['name', 'Автостанція'],
      ['dist_prev_station', 'Відстань від попередньої, км'],
    ],
    stops
  );
  modalBody.append(card);
  modalFooter.append(button('Закрити', 'secondary', () => modal.close()));
  modal.showModal();
}

async function routeForm(record) {
  await loadCatalogs(['stations']);
  const stops = record
    ? await api(`/api/routes/${record.id}/stops`)
    : [
        { id_station: '', dist_prev_station: 0 },
        { id_station: '', dist_prev_station: 1 },
      ];

  prepareModal(record ? `Редагувати маршрут №${record.number_route}` : 'Новий маршрут');
  const num = field(
    { key: 'number_route', label: 'Номер маршруту', max: 20 },
    record?.number_route || ''
  );
  modalBody.append(num.outer, elem('h3', '', 'Зупинки за порядком руху'));

  const container = elem('div', 'stop-list');
  modalBody.append(container);

  const entries = stops.map((x) => ({
    station: String(x.id_station || ''),
    distance: String(x.dist_prev_station ?? 0),
  }));

  const repaint = () => {
    container.replaceChildren();
    entries.forEach((entry, i) => {
      const item = elem('div', 'stop-row');
      const idx = elem('div', 'stop-index', i + 1);
      const sel = field(
        {
          key: `stop-${i}`,
          label: 'Автостанція',
          type: 'select',
          choices: chooseOptions(catalogs.stations, 'станцію'),
        },
        entry.station
      );
      const dist = field(
        {
          key: `dist-${i}`,
          label: 'Км від попередньої',
          type: 'number',
          min: i === 0 ? 0 : 0.01,
          max: 99999,
          step: 0.01,
        },
        i === 0 ? '0' : entry.distance
      );
      const drop = button('×', 'danger small', () => {
        if (entries.length <= 2) {
          modalError('Маршрут повинен мати щонайменше дві станції.');
          return;
        }
        entries.splice(i, 1);
        repaint();
      });

      sel.ctrl.addEventListener('change', () => {
        entries[i].station = sel.ctrl.value;
      });
      dist.ctrl.addEventListener('input', () => {
        entries[i].distance = dist.ctrl.value;
      });
      if (i === 0) {
        dist.ctrl.disabled = true;
      }

      item.append(idx, sel.outer, dist.outer, drop);
      container.append(item);
    });
  };

  repaint();

  modalBody.append(
    button('+ Додати зупинку', 'secondary', () => {
      if (entries.length >= 100) {
        modalError('Максимум 100 зупинок.');
        return;
      }
      entries.push({ station: '', distance: '1' });
      repaint();
    }),
    elem(
      'div',
      'hint-box',
      'Перша зупинка має відстань 0. Для решти вкажи відстань від попередньої станції.'
    )
  );

  submitModal(async () => {
    const ids = entries.map((x) => Number(x.station));
    if (ids.some((x) => !x)) {
      throw Error('Оберіть усі автостанції.');
    }
    if (new Set(ids).size !== ids.length) {
      throw Error('Одна станція не може повторюватися в маршруті.');
    }
    const payload = {
      number_route: num.ctrl.value,
      stops: entries.map((x, i) => ({
        id_station: Number(x.station),
        dist_prev_station: i === 0 ? 0 : Number(x.distance),
      })),
    };
    await mutation(`/api/routes${record ? `/${record.id}` : ''}`, record ? 'PUT' : 'POST', payload);
  });
}

async function showTrips() {
  await loadCatalogs(['routes', 'transport', 'drivers']);
  page(
    'Рейси та розклад',
    'Поїздки конкретних автобусів із датою відправлення й прибуття.',
    [button('+ Створити рейс', 'primary', () => attempt(() => tripForm(null)))]
  );

  const card = panel('Розклад руху');
  const filters = elem('div', 'filters');
  const route = field({
    key: 'filter_route',
    label: 'Маршрут',
    optional: true,
    type: 'select',
    choices: [['', 'Усі маршрути'], ...chooseOptions(catalogs.routes, 'маршрут').slice(1)],
  });
  const date = field({
    key: 'filter_date',
    label: 'Дата відправлення',
    type: 'date',
    optional: true,
  });

  const table = elem('div');
  const load = async () => {
    let path = '/api/trips';
    if (route.ctrl.value) {
      path += `?route_id=${route.ctrl.value}`;
    } else if (date.ctrl.value) {
      path += `?date=${date.ctrl.value}`;
    }

    const data = await api(path);
    table.replaceChildren();
    renderTable(
      table,
      [
        ['id', 'ID'],
        ['route_number', 'Маршрут', 'route'],
        ['license_plate', 'Автобус'],
        ['driver', 'Водій'],
        ['date_dispatch', 'Дата виїзду'],
        ['time_dispatch', 'Час'],
        ['date_arrive', 'Прибуття'],
        ['time_arrive', 'Час'],
      ],
      data,
      (r) => [
        ['Змінити', 'secondary', () => attempt(() => tripForm(r))],
        [
          'Видалити',
          'danger',
          () => confirmDelete(`рейс #${r.id}`, () => mutation(`/api/trips/${r.id}`, 'DELETE')),
        ],
      ]
    );
  };

  filters.append(
    route.outer,
    date.outer,
    button('Показати', 'secondary', () => attempt(load)),
    button('Скинути', 'secondary', () => {
      route.ctrl.value = '';
      date.ctrl.value = '';
      attempt(load);
    })
  );

  card.append(filters, table);
  view.append(card);
  await load();
}

async function tripForm(record) {
  await loadCatalogs(['routes', 'transport', 'drivers']);
  const details = record ? (await api(`/api/trips/${record.id}/details`))[0] || {} : {};
  if (details.time_dispatch) details.time_dispatch = String(details.time_dispatch).slice(0, 5);
  if (details.time_arrive) details.time_arrive = String(details.time_arrive).slice(0, 5);

  const fields = [
    { key: 'id_route', label: 'Маршрут', type: 'select', choices: chooseOptions(catalogs.routes, 'маршрут') },
    { key: 'id_transport', label: 'Автобус', type: 'select', choices: chooseOptions(catalogs.transport, 'автобус') },
    { key: 'id_driver', label: 'Водій', type: 'select', choices: chooseOptions(catalogs.drivers, 'водія') },
    { key: 'date_dispatch', label: 'Дата відправлення', type: 'date' },
    { key: 'time_dispatch', label: 'Час відправлення', type: 'time' },
    { key: 'date_arrive', label: 'Дата прибуття', type: 'date' },
    { key: 'time_arrive', label: 'Час прибуття', type: 'time' },
  ];

  openForm(record ? `Редагувати рейс #${record.id}` : 'Новий рейс', fields, details, async (data) => {
    for (const key of ['id_route', 'id_transport', 'id_driver']) {
      data[key] = Number(data[key]);
    }
    data.time_dispatch = String(data.time_dispatch).slice(0, 5);
    data.time_arrive = String(data.time_arrive).slice(0, 5);
    await mutation(`/api/trips${record ? `/${record.id}` : ''}`, record ? 'PUT' : 'POST', data);
  });
}

async function showTickets() {
  await loadCatalogs(['trips', 'routes']);
  page('Квитки та бронювання', 'Перевірка місць, бронювання, продаж та обробка квитків.', [
    button('+ Оформити квиток', 'primary', () => attempt(() => ticketForm(null))),
  ]);

  const card = panel('Квитки');
  const filters = elem('div', 'filters');
  const tripSelect = field({
    key: 'filter_trip',
    label: 'Рейс',
    optional: true,
    type: 'select',
    choices: [['', 'Усі рейси'], ...chooseOptions(catalogs.trips, 'рейс').slice(1)],
  });
  const code = field({
    key: 'filter_code',
    label: 'Пошук за кодом',
    optional: true,
    placeholder: 'Код бронювання',
  });
  const table = elem('div');

  const load = async () => {
    let path = '/api/tickets';
    if (code.ctrl.value) {
      path += `?code=${encodeURIComponent(code.ctrl.value)}`;
    } else if (tripSelect.ctrl.value) {
      path += `?trip_id=${tripSelect.ctrl.value}`;
    }

    const data = await api(path);
    table.replaceChildren();
    renderTable(
      table,
      [
        ['id', 'ID'],
        ['code_ticket', 'Код', 'mono'],
        ['id_trip', 'Рейс'],
        ['passenger', 'Пасажир'],
        ['place_number', 'Місце'],
        ['departure', 'Звідки'],
        ['arrival', 'Куди'],
        ['ticket_price', 'Ціна'],
        ['ticket_status', 'Статус', 'status'],
      ],
      data,
      (r) => {
        if (r.ticket_status === 'BOOKED') {
          return [
            ['Продати', 'flat', () => confirmTicket(r, 'sell')],
            ['Змінити', 'secondary', () => attempt(() => ticketForm(r))],
            ['Скасувати', 'danger', () => confirmTicket(r, 'cancel')],
          ];
        }
        if (r.ticket_status === 'CANCELLED') {
          return [
            [
              'Видалити',
              'danger',
              () =>
                confirmDelete(`скасований квиток #${r.id}`, () =>
                  mutation(`/api/tickets/${r.id}`, 'DELETE')
                ),
            ],
          ];
        }
        return [
          [
            'Перегляд',
            'secondary',
            () => {
              prepareModal('Проданий квиток');
              const info = elem(
                'div',
                'hint-box',
                `Код: ${r.code_ticket}\nРейс: ${r.id_trip}\nМісце: ${r.place_number}\nМаршрут: ${r.departure} → ${r.arrival}\nЦіна: ${r.ticket_price} грн\nДата продажу: ${r.sale_date ?? '—'}`
              );
              info.style.whiteSpace = 'pre-line';
              modalBody.append(info);
              modalFooter.append(button('Закрити', 'secondary', () => modal.close()));
              modal.showModal();
            },
          ],
        ];
      }
    );
  };

  filters.append(
    tripSelect.outer,
    code.outer,
    button('Знайти', 'secondary', () => attempt(load)),
    button('Скинути', 'secondary', () => {
      tripSelect.ctrl.value = '';
      code.ctrl.value = '';
      attempt(load);
    })
  );

  card.append(filters, table);
  view.append(card);
  await load();
}

function confirmTicket(r, action) {
  const isSell = action === 'sell';
  const promptText = isSell
    ? `Підтвердити оплату квитка ${r.code_ticket}?`
    : `Скасувати бронь ${r.code_ticket}?`;
  if (!confirm(promptText)) return;

  attempt(async () => {
    await mutation(`/api/tickets/${encodeURIComponent(r.code_ticket)}/${action}`, 'POST');
    setNotice(isSell ? 'Квиток продано.' : 'Бронювання скасовано.');
    await renderPage();
  });
}

async function ticketForm(record) {
  await loadCatalogs(['routes', 'trips', 'passengers']);
  const detail = record ? (await api(`/api/tickets/${record.id}/details`))[0] || {} : {};
  prepareModal(record ? 'Редагувати бронювання' : 'Оформити квиток');

  const grid = elem('div', 'grid2');
  modalBody.append(grid);

  const tripField = field(
    { key: 'id_trip', label: 'Рейс', type: 'select', choices: chooseOptions(catalogs.trips, 'рейс') },
    detail.id_trip
  );
  const existingPerson = record
    ? catalogs.passengers.find((p) => String(p.id) === String(detail.id_passenger))
    : null;
  if (record && !existingPerson) throw Error('Пасажира цього бронювання не знайдено.');
  const surname = field(
    { key: 'passenger_surname', label: 'Прізвище пасажира', max: 100,
      placeholder: 'Прізвище' }, existingPerson?.surname ?? ''
  );
  const firstName = field(
    { key: 'passenger_name', label: "Ім'я пасажира", max: 100,
      placeholder: "Ім'я" }, existingPerson?.name ?? ''
  );
  const phone = field(
    { key: 'passenger_phone', label: 'Номер телефону', type: 'tel', max: 20,
      placeholder: '+380...' }, existingPerson?.phone ?? ''
  );
  phone.ctrl.autocomplete = 'tel';
  surname.ctrl.autocomplete = 'family-name';
  firstName.ctrl.autocomplete = 'given-name';
  const from = field(
    { key: 'id_station_dispatch', label: 'Станція посадки', type: 'select', choices: [] },
    detail.id_station_dispatch
  );
  const to = field(
    { key: 'id_station_arrive', label: 'Станція виходу', type: 'select', choices: [] },
    detail.id_station_arrive
  );
  const price = field(
    { key: 'ticket_price', label: 'Вартість, грн', type: 'number', min: 0, max: 999999.99, step: 0.01 },
    detail.ticket_price
  );

  grid.append(tripField.outer, surname.outer, firstName.outer, phone.outer,
              from.outer, to.outer, price.outer);

  const matches = elem('div', 'passenger-matches span-all');
  const personHelp = elem('div', 'small-note',
    'Введи номер телефону або ім’я. Наявного пасажира можна вибрати зі списку; нового буде додано під час оформлення квитка.');
  matches.append(personHelp);
  grid.append(matches);

  const digits = (value) => String(value ?? '').replace(/\D/g, '');
  function selectPassenger(item) {
    surname.ctrl.value = item.surname;
    firstName.ctrl.value = item.name;
    phone.ctrl.value = item.phone;
    personHelp.textContent = 'Знайдено пасажира в базі. Новий запис не створюватиметься.';
    matches.querySelector('.passenger-suggestions')?.remove();
  }
  function updatePassengerMatches() {
    matches.querySelector('.passenger-suggestions')?.remove();
    const phoneTerm = digits(phone.ctrl.value);
    const textTerm = `${surname.ctrl.value} ${firstName.ctrl.value}`.trim().toLocaleLowerCase('uk-UA');
    const exact = catalogs.passengers.find((p) =>
      phoneTerm.length >= 9 && digits(p.phone) === phoneTerm
    );
    if (exact) {
      // A complete phone number identifies one passenger (UNIQUE in MariaDB).
      selectPassenger(exact);
      return;
    }
    if (phoneTerm.length < 3 && textTerm.length < 3) {
      personHelp.textContent = 'Почни вводити телефон або ПІБ для пошуку пасажира.';
      return;
    }
    const suggestions = catalogs.passengers.filter((p) => {
      const phoneMatches = phoneTerm.length >= 3 && digits(p.phone).includes(phoneTerm);
      const full = `${p.surname} ${p.name}`.toLocaleLowerCase('uk-UA');
      const nameMatches = textTerm.length >= 3 && full.includes(textTerm);
      return phoneMatches || nameMatches;
    }).slice(0, 6);
    if (!suggestions.length) {
      personHelp.textContent = 'Збігів немає. Нового пасажира створимо разом із квитком.';
      return;
    }
    personHelp.textContent = 'Знайдені пасажири — натисни, щоб підставити дані:';
    const list = elem('div', 'passenger-suggestions');
    suggestions.forEach((p) => {
      list.append(button(`${p.surname} ${p.name} · ${p.phone}`,
        'passenger-suggestion', () => selectPassenger(p)));
    });
    matches.append(list);
  }
  [surname.ctrl, firstName.ctrl, phone.ctrl].forEach((input) => {
    input.addEventListener('input', updatePassengerMatches);
  });
  if (record) personHelp.textContent = 'Дані пасажира для цього бронювання.';

  if (record) {
    tripField.ctrl.disabled = true;
    from.ctrl.dataset.original = detail.id_station_dispatch;
    to.ctrl.dataset.original = detail.id_station_arrive;
  }

  const seatBox = elem('div', 'span-all');
  const seatLabel = elem('h3', '', 'Оберіть вільне місце');
  const seats = elem('div', 'seat-grid');
  const seatNote = elem('div', 'small-note', 'Оберіть рейс і ділянку маршруту.');
  const seatHidden = elem('input');
  seatHidden.type = 'hidden';
  seatHidden.value = detail.place_number || '';
  seatHidden.name = 'place_number';

  seatBox.append(seatLabel, seatNote, seats, seatHidden);
  modalBody.append(seatBox);

  let seatLoadingId = 0;

  async function refreshStops() {
    const selectedTrip = tripField.ctrl.value;
    from.ctrl.replaceChildren();
    to.ctrl.replaceChildren();
    seats.replaceChildren();
    seatHidden.value = '';

    if (!selectedTrip) return;

    const tripData = (await api(`/api/trips/${selectedTrip}/details`))[0];
    if (!tripData) throw Error('Рейс не знайдено.');

    const stops = await api(`/api/routes/${tripData.id_route}/stops`);
    for (const s of stops) {
      for (const ctrl of [from.ctrl, to.ctrl]) {
        const option = elem('option', '', `${s.station_order}. ${s.name}`);
        option.value = s.id_station;
        ctrl.append(option);
      }
    }

    if (record) {
      from.ctrl.value = detail.id_station_dispatch;
      to.ctrl.value = detail.id_station_arrive;
    } else {
      to.ctrl.selectedIndex = Math.max(0, stops.length - 1);
    }

    await refreshSeats();
  }

  async function refreshSeats() {
    const token = ++seatLoadingId;
    seats.replaceChildren();
    seatNote.textContent = 'Завантаження доступних місць…';
    seatHidden.value = '';

    if (!tripField.ctrl.value || !from.ctrl.value || !to.ctrl.value) return;

    try {
      const available = await api(
        `/api/tickets/available-seats?trip_id=${tripField.ctrl.value}&from=${from.ctrl.value}&to=${to.ctrl.value}`
      );
      if (token !== seatLoadingId) return;

      const originalSeat = Number(detail.place_number);
      const sameSegment =
        record &&
        originalSeat &&
        String(from.ctrl.value) === String(detail.id_station_dispatch) &&
        String(to.ctrl.value) === String(detail.id_station_arrive);

      if (sameSegment && !available.includes(originalSeat)) {
        available.push(originalSeat);
      }

      available.sort((a, b) => a - b);
      seatNote.textContent = available.length
        ? `Вільних місць: ${available.length}`
        : 'На цій ділянці немає вільних місць.';

      if (record && available.includes(originalSeat)) {
        seatHidden.value = String(originalSeat);
      }

      for (const num of available) {
        const isSelected = String(num) === String(seatHidden.value);
        const seatBtn = elem('button', `seat${isSelected ? ' selected' : ''}`, num);
        seatBtn.type = 'button';
        seatBtn.addEventListener('click', () => {
          seatHidden.value = String(num);
          seats.querySelectorAll('button').forEach((x) => {
            x.classList.toggle('selected', x === seatBtn);
          });
        });
        seats.append(seatBtn);
      }
    } catch (e) {
      seatNote.textContent = e.message;
      modalError(e.message);
    }
  }

  tripField.ctrl.addEventListener('change', () => attempt(refreshStops));
  from.ctrl.addEventListener('change', () => attempt(refreshSeats));
  to.ctrl.addEventListener('change', () => attempt(refreshSeats));
  await refreshStops();

  modalBody.append(
    elem(
      'div',
      'hint-box',
      'Місце перевіряється саме на вибраній ділянці. Один номер може використовуватися на різних неперетинних відрізках рейсу.'
    )
  );

  const makePayload = () => {
    if (!seatHidden.value) {
      throw Error('Вибери вільне місце.');
    }
    if (from.ctrl.value === to.ctrl.value) {
      throw Error('Станції посадки та виходу повинні відрізнятися.');
    }
    if (!/^[+\d() -]{5,20}$/.test(phone.ctrl.value.trim())) {
      throw Error('Вкажи коректний номер телефону.');
    }
    return {
      id_trip: Number(tripField.ctrl.value),
      passenger: {
        surname: surname.ctrl.value.trim(),
        name: firstName.ctrl.value.trim(),
        phone: phone.ctrl.value.trim(),
      },
      place_number: Number(seatHidden.value),
      id_station_dispatch: Number(from.ctrl.value),
      id_station_arrive: Number(to.ctrl.value),
      ticket_price: Number(price.ctrl.value),
    };
  };

  function addSubmit(label, endpoint, method) {
    const btn = elem('button', 'btn primary', label);
    btn.type = 'button';
    btn.addEventListener('click', async () => {
      if (!modalForm.reportValidity()) return;
      btn.disabled = true;
      try {
        const payload = makePayload();
        if (record) delete payload.id_trip;
        const response = await mutation(endpoint, method, payload);
        modal.close();
        setNotice(
          response.code ? `Квиток оформлено. Код: ${response.code}` : 'Бронювання змінено.'
        );
        await renderPage();
      } catch (e) {
        modalError(e.message);
      } finally {
        btn.disabled = false;
      }
    });
    modalFooter.append(btn);
  }

  modalFooter.append(button('Скасувати', 'secondary', () => modal.close()));
  if (record) {
    addSubmit('Зберегти зміни', `/api/tickets/${record.id}`, 'PUT');
  } else {
    addSubmit('Забронювати', '/api/tickets/book', 'POST');
    addSubmit('Купити одразу', '/api/tickets/buy', 'POST');
  }

  modalForm.onsubmit = (e) => e.preventDefault();
  modal.showModal();
}

async function showSearch() {
  await loadCatalogs(['stations', 'routes']);
  page('Пошук маршруту', 'Пряме сполучення або поїздка з пересадками (до двох).');

  const modes = elem('div', 'tabs');
  const direct = button('Прямі маршрути', 'tab active');
  const connections = button('Рейси з пересадками', 'tab');
  modes.append(direct, connections);
  view.append(modes);

  const card = panel('Параметри пошуку');
  const filters = elem('div', 'filters');
  const from = field({
    key: 'from',
    label: 'Звідки',
    type: 'select',
    choices: chooseOptions(catalogs.stations, 'станцію'),
  });
  const to = field({
    key: 'to',
    label: 'Куди',
    type: 'select',
    choices: chooseOptions(catalogs.stations, 'станцію'),
  });
  const date = field({ key: 'date', label: 'Дата', type: 'date' }, todayISO());
  const time = field({ key: 'time', label: 'Не раніше', type: 'time' }, '07:00');
  const transfers = field(
    {
      key: 'max_transfers',
      label: 'Пересадки (макс.)',
      type: 'select',
      choices: [
        [0, 'Без пересадок'],
        [1, 'Одна'],
        [2, 'До двох'],
      ],
    },
    '2'
  );
  const run = button('Знайти', 'primary', () => attempt(search));

  filters.append(from.outer, to.outer);
  const extra = elem('div', 'filters');
  extra.append(date.outer, time.outer, transfers.outer);
  const actions = elem('div', 'filters');
  actions.append(run);
  card.append(filters, extra, actions);
  view.append(card);

  const result = elem('div', 'route-list');
  view.append(result);

  let mode = 'direct';
  function toggle(next) {
    mode = next;
    direct.className = `btn tab ${mode === 'direct' ? 'active' : ''}`;
    connections.className = `btn tab ${mode === 'connections' ? 'active' : ''}`;
    extra.hidden = mode === 'direct';
    result.replaceChildren();
  }

  direct.onclick = () => toggle('direct');
  connections.onclick = () => toggle('connections');
  toggle('direct');

  async function search() {
    if (!from.ctrl.value || !to.ctrl.value) {
      throw Error('Оберіть обидві станції.');
    }
    if (from.ctrl.value === to.ctrl.value) {
      throw Error('Станції відправлення і прибуття мають відрізнятися.');
    }

    result.replaceChildren();

    if (mode === 'direct') {
      const data = await api(`/api/search/direct?from=${from.ctrl.value}&to=${to.ctrl.value}`);
      const c = panel('Прямі маршрути', `Знайдено ${data.length}`);
      renderTable(
        c,
        [
          ['number_route', 'Маршрут', 'route'],
          ['from_order', 'Посадка: зупинка №'],
          ['to_order', 'Вихід: зупинка №'],
        ],
        data
      );
      result.append(c);
      return;
    }

    if (!date.ctrl.value || !time.ctrl.value) {
      throw Error('Вкажи дату та час відправлення.');
    }

    const hhmm = time.ctrl.value.slice(0, 5);
    const data = await api(
      `/api/search/connections?from=${from.ctrl.value}&to=${to.ctrl.value}&date=${date.ctrl.value}&time=${encodeURIComponent(hhmm)}&max_transfers=${transfers.ctrl.value}`
    );

    result.append(
      elem(
        'div',
        'hint-box',
        'Час на проміжних станціях орієнтовний: він обчислюється за відстанню. Мінімальний час пересадки — 15 хвилин. Пошук охоплює 48 годин.'
      )
    );

    if (!data.length) {
      result.append(elem('div', 'empty', 'Немає відповідних рейсів у вибраний період.'));
      return;
    }

    for (let i = 0; i < data.length; i++) {
      const option = data[i];
      const optionCard = elem('article', 'card connection-card');
      const head = elem('div', 'connection-head');
      head.append(
        elem('strong', '', `Варіант ${i + 1} · ${option.transfers} пересадок`),
        elem(
          'span',
          'badge',
          `${Math.floor(option.duration_minutes / 60)} год ${option.duration_minutes % 60} хв`
        )
      );
      optionCard.append(head);

      for (const leg of option.legs) {
        const line = elem('div', 'pathline');
        line.append(
          elem('b', '', `${leg.from_name} → ${leg.to_name}`),
          elem(
            'small',
            '',
            `Маршрут ${routeLabel(leg.route_number)} · Рейс ${leg.trip_id} · ${leg.departure} — ${leg.arrival}`
          )
        );
        optionCard.append(line);
      }

      result.append(optionCard);
    }
  }
}

async function showReports() {
  await loadCatalogs(['routes']);
  page('Звіти', 'Продаж квитків та завантаженість маршрутів, автобусів і водіїв.', [
    button('Друк', 'secondary', () => window.print()),
  ]);

  const tabs = elem('div', 'tabs');
  const modes = [
    ['cash', 'Касова відомість'],
    ['route', 'Завантаженість маршрутів'],
    ['fleet', 'Транспорт і водії'],
  ];

  for (const [mode, label] of modes) {
    const btn = button(label, `tab${mode === reportMode ? ' active' : ''}`, () => {
      reportMode = mode;
      attempt(showReports);
    });
    tabs.append(btn);
  }
  view.append(tabs);

  const card = panel('Період звіту');
  const filters = elem('div', 'filters');
  const result = elem('div', 'report-block');

  const now = new Date();
  const year = field(
    { key: 'year', label: 'Рік', type: 'number', min: 1970, max: 9999 },
    now.getFullYear()
  );
  const month = field(
    {
      key: 'month',
      label: 'Місяць',
      type: 'select',
      choices: Array.from({ length: 12 }, (_, i) => [
        i + 1,
        new Date(2026, i, 1).toLocaleDateString('uk-UA', { month: 'long' }),
      ]),
    },
    String(now.getMonth() + 1)
  );
  const from = field({ key: 'from', label: 'Від', type: 'date' }, `${now.getFullYear()}-01-01`);
  const to = field({ key: 'to', label: 'До', type: 'date' }, `${now.getFullYear()}-12-31`);
  const run = button('Побудувати звіт', 'primary', () => attempt(load));

  if (reportMode === 'cash') {
    filters.append(year.outer, month.outer);
  } else {
    filters.append(from.outer, to.outer);
  }
  filters.append(run);
  card.append(filters);
  view.append(card, result);

  async function load() {
    result.replaceChildren();

    if (reportMode === 'cash') {
      const d = await api(`/api/reports/cash?year=${year.ctrl.value}&month=${month.ctrl.value}`);
      const p = panel('Касова відомість');
      const totals = elem('div', 'report-total');
      totals.append(elem('div', '', `Продано квитків: ${d.tickets}`), elem('strong', '', `${d.total_uah} грн`));
      p.append(totals);
      renderTable(
        p,
        [
          ['sale_date', 'Дата продажу'],
          ['number_route', 'Маршрут', 'route'],
          ['tickets_sold', 'Квитків'],
          ['total_uah', 'Виручка, грн'],
        ],
        d.rows
      );
      result.append(p);
      return;
    }

    const qs = `?from=${from.ctrl.value}&to=${to.ctrl.value}`;

    if (reportMode === 'route') {
      const rows = await api(`/api/reports/route-load${qs}`);
      const p = panel('Завантаженість маршрутів', 'За пасажиро-кілометрами / місце-кілометрами');
      renderTable(
        p,
        [
          ['number_route', 'Маршрут', 'route'],
          ['trips', 'Рейсів'],
          ['tickets', 'Проданих квитків'],
          ['passenger_km', 'Пас.-км'],
          ['seat_km', 'Місце-км'],
          ['load', 'Завантаженість'],
        ],
        rows
      );
      result.append(p);
      return;
    }

    const d = await api(`/api/reports/bus-driver-load${qs}`);
    const buses = panel('Завантаженість автобусів');
    renderTable(
      buses,
      [
        ['transport', 'Автобус'],
        ['trips', 'Рейсів'],
        ['distance_km', 'Кілометри'],
        ['tickets', 'Квитки'],
        ['load', 'Завантаженість'],
      ],
      d.buses
    );

    const drivers = panel('Робота водіїв', 'Години — тривалість призначених рейсів');
    renderTable(
      drivers,
      [
        ['driver', 'Водій'],
        ['trips', 'Рейсів'],
        ['hours', 'Години рейсів'],
        ['distance_km', 'Кілометри'],
        ['tickets', 'Квитки'],
        ['load', 'Завантаженість'],
      ],
      d.drivers
    );

    result.append(buses, drivers);
  }

  await load();
}

async function renderPage() {
  view.replaceChildren(elem('div', 'loading', 'Завантаження даних…'));
  switch (currentPage) {
    case 'dashboard':
      return showDashboard();
    case 'transport':
    case 'drivers':
    case 'stations':
    case 'passengers':
      return showDirectory(currentPage);
    case 'routes':
      return showRoutes();
    case 'trips':
      return showTrips();
    case 'tickets':
      return showTickets();
    case 'search':
      return showSearch();
    case 'reports':
      return showReports();
  }
}

function navigate(pageName) {
  if (!pages[pageName]) return;
  currentPage = pageName;
  document.querySelectorAll('.nav-item').forEach((item) => {
    item.classList.toggle('active', item.dataset.page === pageName);
  });
  document.querySelector('#current-crumb').textContent = pages[pageName];
  document.querySelector('#sidebar').classList.remove('open');
  history.replaceState(null, '', `#${pageName}`);
  setNotice('');
  attempt(renderPage);
}

async function health() {
  const pill = document.querySelector('#server-pill');
  if (!pill) return;
  try {
    await api('/api/health');
    pill.classList.remove('offline');
    pill.querySelector('span').textContent = 'MariaDB підключено';
  } catch (e) {
    pill.classList.add('offline');
    pill.querySelector('span').textContent = 'Немає з’єднання';
    setNotice(e.message, true);
  }
}

for (const navItem of document.querySelectorAll('.nav-item')) {
  navItem.addEventListener('click', () => navigate(navItem.dataset.page));
}

document.querySelector('#mobile-toggle').addEventListener('click', () => {
  document.querySelector('#sidebar').classList.toggle('open');
});

document.querySelector('#refresh')?.addEventListener('click', () => {
  attempt(renderPage);
  health();
});

document.querySelector('#modal-close').addEventListener('click', () => modal.close());

modal.addEventListener('click', (e) => {
  if (e.target === modal) modal.close();
});

window.addEventListener('unhandledrejection', (e) => {
  setNotice(e.reason?.message || 'Невідома помилка', true);
  e.preventDefault();
});

const initialHash = location.hash.slice(1);
navigate(pages[initialHash] ? initialHash : 'dashboard');
health();