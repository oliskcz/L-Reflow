import React, { useEffect, useRef, useState } from "react";
import { createRoot } from "react-dom/client";

const STAGE_NAMES = [
  "START",
  "RAMP",
  "SOAK",
  "REFLOW START",
  "REFLOW END",
  "COOL",
  "STOP"
];

const NAV_GROUPS = [
  {
    label: "CONTROL",
    items: [
      { id: "monitor", label: "Monitor", icon: "pulse" },
      { id: "profiles", label: "Profiles", icon: "flame" },
      { id: "sessions", label: "Sessions", icon: "list" },
      { id: "system", label: "System", icon: "cpu" }
    ]
  }
];

const ALL_NAV = NAV_GROUPS.flatMap(g => g.items);

function Icon({ name }) {
  const props = {
    viewBox: "0 0 16 16",
    fill: "none",
    stroke: "currentColor",
    strokeWidth: "1.4",
    strokeLinecap: "round",
    strokeLinejoin: "round",
    "aria-hidden": "true"
  };

  switch (name) {
    case "pulse":
      return (
        <svg {...props}>
          <path d="M1.5 8h3l2-4.5 3 9 2-4.5h3" />
        </svg>
      );
    case "flame":
      return (
        <svg {...props}>
          <path d="M8 1.8c1.5 2.4 4.2 3.8 4.2 7a4.2 4.2 0 1 1-8.4 0c0-1.4.6-2.5 1.5-3.4.2 1.2 1 1.7 1.4 1.7 0-1.8.4-3.7 1.3-5.3z" />
        </svg>
      );
    case "list":
      return (
        <svg {...props}>
          <path d="M5 4h9M5 8h9M5 12h9" />
          <circle cx="2.5" cy="4" r="0.6" fill="currentColor" />
          <circle cx="2.5" cy="8" r="0.6" fill="currentColor" />
          <circle cx="2.5" cy="12" r="0.6" fill="currentColor" />
        </svg>
      );
    case "cpu":
      return (
        <svg {...props}>
          <rect x="4" y="4" width="8" height="8" rx="1" />
          <path d="M6.5 1.8V4M9.5 1.8V4M6.5 12v2.2M9.5 12v2.2M1.8 6.5H4M1.8 9.5H4M12 6.5h2.2M12 9.5h2.2" />
        </svg>
      );
    default:
      return null;
  }
}

async function request(path, options = {}) {
  const response = await fetch(path, {
    cache: "no-store",
    credentials: "same-origin",
    ...options
  });

  if (!response.ok) {
    throw new Error(await response.text());
  }

  return response.json();
}

function formatDuration(seconds) {
  const total = Math.max(0, Math.floor(seconds || 0));
  const h = Math.floor(total / 3600);
  const m = Math.floor(total / 60) % 60;
  const s = total % 60;
  const pad = n => String(n).padStart(2, "0");
  return h ? `${pad(h)}:${pad(m)}:${pad(s)}` : `${pad(m)}:${pad(s)}`;
}

function formatTemp(value) {
  return Number.isFinite(value) ? `${value.toFixed(1)} °C` : "—";
}

function interpolateSeries(series, time, stepped = false) {
  if (!series.length) return null;
  if (time <= series[0][0]) return series[0][1];
  const last = series[series.length - 1];
  if (time >= last[0]) return last[1];

  if (stepped) {
    let val = series[0][1];
    for (let i = 1; i < series.length; i++) {
      if (series[i][0] > time) break;
      val = series[i][1];
    }
    return val;
  }

  for (let i = 1; i < series.length; i++) {
    const [t1, v1] = series[i - 1];
    const [t2, v2] = series[i];
    if (time <= t2) {
      if (t2 === t1) return v2;
      const ratio = (time - t1) / (t2 - t1);
      return v1 + (v2 - v1) * ratio;
    }
  }
  return null;
}

const THEME_NAMES = ["green", "blue", "red", "yellow", "orange"];
const LANG_CODES = ["en", "es", "ru", "zh", "sk"];

const I18N = {
  en: {
    monitor: "Monitor",
    profiles: "Profiles",
    sessions: "Sessions",
    system: "System",
    control: "CONTROL",
    connected: "Connected",
    offline: "Offline",
    plateTemp: "PLATE TEMPERATURE",
    estSetpoint: "EST. SETPOINT",
    target: "TARGET",
    fan1: "FAN 1",
    session: "SESSION",
    elapsed: "ELAPSED",
    tal: "TIME ABOVE LIQ",
    liveTemp: "Live temperature",
    clear: "Clear",
    sensorFault: "Sensor fault",
    idle: "Idle",
    heatingNote: "Heating is controlled on the device. Lyrion Reflow Control does not start physical heating from the browser.",
    reflow: "Reflow",
    bake: "Bake",
    deviceTest: "Device Test",
    profile: "PROFILE",
    newBtn: "New",
    duplicate: "Duplicate",
    exportBtn: "Export",
    importJson: "Import JSON",
    deleteBtn: "Delete",
    save: "Save",
    confirmDelete: "Confirm delete",
    cancel: "Cancel",
    pointsMeta: "Points & metadata",
    preview: "Profile preview",
    dragHint: "Drag · click add · right-click remove",
    overlayLive: "Overlay live",
    hideLive: "Hide live",
    peak: "PEAK",
    duration: "DURATION",
    points: "POINTS",
    recordedSessions: "Recorded sessions",
    refresh: "Refresh",
    noSessions: "No stored sessions.",
    viewGraph: "View graph",
    close: "Close",
    downloadCsv: "Download CSV",
    sensor: "Sensor",
    runtime: "Runtime",
    otaTitle: "Over-the-air firmware update",
    installFw: "Install firmware",
    confirmInstall: "Confirm install & reboot"
  },
  es: {
    monitor: "Monitor",
    profiles: "Perfiles",
    sessions: "Sesiones",
    system: "Sistema",
    control: "CONTROL",
    connected: "Conectado",
    offline: "Sin conexión",
    plateTemp: "TEMPERATURA PLACA",
    estSetpoint: "CONS. EST.",
    target: "OBJETIVO",
    fan1: "VENT. 1",
    session: "SESIÓN",
    elapsed: "TRANSCURRIDO",
    tal: "TIEMPO SOBRE LIQ",
    liveTemp: "Temperatura en vivo",
    clear: "Limpiar",
    sensorFault: "Fallo sensor",
    idle: "Reposo",
    heatingNote: "El calentamiento se controla en el dispositivo, no desde el navegador.",
    reflow: "Reflujo",
    bake: "Hornear",
    deviceTest: "Prueba",
    profile: "PERFIL",
    newBtn: "Nuevo",
    duplicate: "Duplicar",
    exportBtn: "Exportar",
    importJson: "Importar JSON",
    deleteBtn: "Eliminar",
    save: "Guardar",
    confirmDelete: "Confirmar",
    cancel: "Cancelar",
    pointsMeta: "Puntos y metadatos",
    preview: "Vista previa",
    dragHint: "Arrastrar · clic añadir · clic der. quitar",
    overlayLive: "Ver en vivo",
    hideLive: "Ocultar vivo",
    peak: "PICO",
    duration: "DURACIÓN",
    points: "PUNTOS",
    recordedSessions: "Sesiones guardadas",
    refresh: "Actualizar",
    noSessions: "Sin sesiones guardadas.",
    viewGraph: "Ver gráfico",
    close: "Cerrar",
    downloadCsv: "Descargar CSV",
    sensor: "Sensor",
    runtime: "Ejecución",
    otaTitle: "Actualización OTA de firmware",
    installFw: "Instalar firmware",
    confirmInstall: "Confirmar y reiniciar"
  },
  ru: {
    monitor: "Монитор",
    profiles: "Профили",
    sessions: "Сессии",
    system: "Система",
    control: "УПРАВЛЕНИЕ",
    connected: "Подключено",
    offline: "Нет связи",
    plateTemp: "ТЕМПЕРАТУРА ПЛАТЫ",
    estSetpoint: "РАСЧ. УСТАВКА",
    target: "ЦЕЛЬ",
    fan1: "ВЕНТ. 1",
    session: "СЕССИЯ",
    elapsed: "ПРОШЛО",
    tal: "ВРЕМЯ ВЫШЕ ЛИКВ.",
    liveTemp: "Текущая температура",
    clear: "Очистить",
    sensorFault: "Ошибка датчика",
    idle: "Ожидание",
    heatingNote: "Нагрев запускается на устройстве, а не из браузера.",
    reflow: "Пайка",
    bake: "Сушка",
    deviceTest: "Тест",
    profile: "ПРОФИЛЬ",
    newBtn: "Новый",
    duplicate: "Копия",
    exportBtn: "Экспорт",
    importJson: "Импорт JSON",
    deleteBtn: "Удалить",
    save: "Сохранить",
    confirmDelete: "Подтвердить",
    cancel: "Отмена",
    pointsMeta: "Точки и параметры",
    preview: "Предпросмотр",
    dragHint: "Тяните · клик доб. · ПКМ удал.",
    overlayLive: "Наложить граф.",
    hideLive: "Скрыть граф.",
    peak: "ПИК",
    duration: "ДЛИТ.",
    points: "ТОЧКИ",
    recordedSessions: "Записанные сессии",
    refresh: "Обновить",
    noSessions: "Нет сохранённых сессий.",
    viewGraph: "График",
    close: "Закрыть",
    downloadCsv: "Скачать CSV",
    sensor: "Датчик",
    runtime: "Работа",
    otaTitle: "Обновление прошивки (OTA)",
    installFw: "Установить прошивку",
    confirmInstall: "Установить и перезагрузить"
  },
  zh: {
    monitor: "监控",
    profiles: "曲线",
    sessions: "记录",
    system: "系统",
    control: "控制",
    connected: "已连接",
    offline: "离线",
    plateTemp: "加热板温度",
    estSetpoint: "估算设定值",
    target: "目标",
    fan1: "风扇 1",
    session: "状态",
    elapsed: "已用时间",
    tal: "液相以上时间",
    liveTemp: "实时温度",
    clear: "清除",
    sensorFault: "传感器故障",
    idle: "待机",
    heatingNote: "加热由设备本地控制，浏览器不会启动物理加热。",
    reflow: "回流焊",
    bake: "烘烤",
    deviceTest: "设备测试",
    profile: "曲线",
    newBtn: "新建",
    duplicate: "复制",
    exportBtn: "导出",
    importJson: "导入 JSON",
    deleteBtn: "删除",
    save: "保存",
    confirmDelete: "确认删除",
    cancel: "取消",
    pointsMeta: "曲线点与参数",
    preview: "曲线预览",
    dragHint: "拖动 · 左键添加 · 右键删除",
    overlayLive: "叠加实时",
    hideLive: "隐藏实时",
    peak: "峰值",
    duration: "时长",
    points: "点数",
    recordedSessions: "历史记录",
    refresh: "刷新",
    noSessions: "暂无记录。",
    viewGraph: "查看曲线",
    close: "关闭",
    downloadCsv: "下载 CSV",
    sensor: "传感器",
    runtime: "运行",
    otaTitle: "OTA 固件更新",
    installFw: "安装固件",
    confirmInstall: "确认安装并重启"
  },
  sk: {
    monitor: "Monitor",
    profiles: "Profily",
    sessions: "Záznamy",
    system: "Systém",
    control: "OVLÁDANIE",
    connected: "Pripojené",
    offline: "Offline",
    plateTemp: "TEPLOTA PLATNE",
    estSetpoint: "ODHAD. HODN.",
    target: "CIEĽ",
    fan1: "VENT. 1",
    session: "RELÁCIA",
    elapsed: "UPLYNULO",
    tal: "ČAS NAD LIQ",
    liveTemp: "Živá teplota",
    clear: "Vymazať",
    sensorFault: "Chyba snímača",
    idle: "Nečinné",
    heatingNote: "Ohrev sa spúšťa na zariadení, nie z prehliadača.",
    reflow: "Pretavenie",
    bake: "Sušenie",
    deviceTest: "Test",
    profile: "PROFIL",
    newBtn: "Nový",
    duplicate: "Duplikovať",
    exportBtn: "Export",
    importJson: "Import JSON",
    deleteBtn: "Zmazať",
    save: "Uložiť",
    confirmDelete: "Potvrdiť",
    cancel: "Zrušiť",
    pointsMeta: "Body a údaje",
    preview: "Náhľad profilu",
    dragHint: "Ťahať · klik pridať · pravý klik zmazať",
    overlayLive: "Zobraziť živé",
    hideLive: "Skryť živé",
    peak: "ŠPIČKA",
    duration: "TRVANIE",
    points: "BODY",
    recordedSessions: "Uložené záznamy",
    refresh: "Obnoviť",
    noSessions: "Žiadne uložené záznamy.",
    viewGraph: "Zobraziť graf",
    close: "Zavrieť",
    downloadCsv: "Stiahnuť CSV",
    sensor: "Snímač",
    runtime: "Beh",
    otaTitle: "OTA aktualizácia firmvéru",
    installFw: "Inštalovať firmvér",
    confirmInstall: "Potvrdiť a reštartovať"
  }
};

function useT(lang) {
  const dict = I18N[lang] || I18N.en;
  return key => dict[key] || I18N.en[key] || key;
}

function Graph({
  points = [],
  actual = [],
  liquidus = 0,
  stepped = false,
  stages = null,
  height = 290,
  ariaLabel = "Temperature graph",
  onPointDrag = null,
  onDragStart = null,
  onAddPoint = null,
  onRemovePoint = null,
  canAddPoint = false,
  showDots = true,
  zoomable = false
}) {
  const [hoverTime, setHoverTime] = useState(null);
  const [hoverPointIndex, setHoverPointIndex] = useState(null);
  const [dragIndex, setDragIndex] = useState(null);
  const [dragPeakTemp, setDragPeakTemp] = useState(null);
  const [dragPeakTime, setDragPeakTime] = useState(null);
  const [viewWindow, setViewWindow] = useState(null);
  const [panning, setPanning] = useState(false);
  const svgRef = useRef(null);
  const uid = useRef(`g-${Math.random().toString(36).slice(2, 8)}`);
  const pointerDownPos = useRef(null);
  const panStartRef = useRef(null);
  const didDrag = useRef(false);

  const width = 880;
  const left = 48;
  const top = 16;
  const right = 18;
  const bottom = 32;
  const plotW = width - left - right;
  const plotH = height - top - bottom;

  const validPoints = points.filter(p => Number.isFinite(p[0]) && Number.isFinite(p[1]));
  const validActual = actual.filter(p => Number.isFinite(p[0]) && Number.isFinite(p[1]));
  const all = [...validPoints, ...validActual];

  const computedMaxTime = Math.max(1, ...all.map(p => p[0]));
  const peakVal = Math.max(liquidus || 0, 0, ...all.map(p => p[1]));
  const computedMaxTemp = Math.max(100, Math.min(450, Math.ceil((peakVal + 20) / 50) * 50));

  // While dragging, allow the axis to grow smoothly right away without shrinking
  // back down mid-drag (which causes jitter). Shrink only after release.
  const maxTime = dragPeakTime !== null ? Math.max(dragPeakTime, computedMaxTime) : computedMaxTime;
  const maxTemp = dragPeakTemp !== null ? Math.max(dragPeakTemp, computedMaxTemp) : computedMaxTemp;

  const minSpan = Math.min(maxTime, 5);
  const domainStart = zoomable && viewWindow ? Math.max(0, Math.min(maxTime - minSpan, viewWindow.start)) : 0;
  const domainEnd = zoomable && viewWindow ? Math.max(domainStart + minSpan, Math.min(maxTime, viewWindow.end)) : maxTime;
  const domainSpan = Math.max(1, domainEnd - domainStart);
  const isZoomed = zoomable && viewWindow !== null && domainSpan < maxTime - 0.5;

  const x = t => left + ((t - domainStart) / domainSpan) * plotW;
  const y = v => top + plotH - (v / maxTemp) * plotH;

  function clampWindow(start, end) {
    let span = Math.max(minSpan, Math.min(maxTime, end - start));
    if (span >= maxTime - 0.5) return null;
    let s = start;
    if (s < 0) s = 0;
    if (s + span > maxTime) s = maxTime - span;
    return { start: s, end: s + span };
  }

  function zoomAt(factor, anchorTime) {
    if (!zoomable || maxTime <= minSpan) return;
    const curStart = viewWindow ? domainStart : 0;
    const curEnd = viewWindow ? domainEnd : maxTime;
    const curSpan = curEnd - curStart;
    const nextSpan = Math.max(minSpan, Math.min(maxTime, curSpan * factor));
    if (nextSpan >= maxTime - 0.5) {
      setViewWindow(null);
      return;
    }
    const ratio = curSpan > 0 ? Math.max(0, Math.min(1, (anchorTime - curStart) / curSpan)) : 0.5;
    const nextStart = anchorTime - ratio * nextSpan;
    setViewWindow(clampWindow(nextStart, nextStart + nextSpan));
  }

  function clientToSvg(clientX, clientY) {
    const rect = svgRef.current.getBoundingClientRect();
    const sx = ((clientX - rect.left) / rect.width) * width;
    const sy = ((clientY - rect.top) / rect.height) * height;
    const t = domainStart + ((sx - left) / plotW) * domainSpan;
    const temp = ((top + plotH - sy) / plotH) * maxTemp;
    return { sx, sy, t, temp };
  }

  function findNearestPoint(sx, sy, radius = 24) {
    if (!onPointDrag) return null;
    let best = null;
    let bestDist = radius;
    for (let i = 0; i < points.length; i++) {
      const [pt, pv] = points[i];
      if (!Number.isFinite(pt) || !Number.isFinite(pv)) continue;
      const dx = x(pt) - sx;
      const dy = y(pv) - sy;
      const d = Math.hypot(dx, dy);
      if (d <= bestDist) {
        bestDist = d;
        best = i;
      }
    }
    return best;
  }

  function buildPath(data, isStepped = false) {
    if (!data.length) return "";
    let d = `M ${x(data[0][0]).toFixed(1)} ${y(data[0][1]).toFixed(1)}`;
    for (let i = 1; i < data.length; i++) {
      const px = x(data[i][0]).toFixed(1);
      const py = y(data[i][1]).toFixed(1);
      d += isStepped ? ` H ${px} V ${py}` : ` L ${px} ${py}`;
    }
    return d;
  }

  const areaPath = validActual.length > 1
    ? `${buildPath(validActual)} L ${x(validActual[validActual.length - 1][0]).toFixed(1)} ${(top + plotH).toFixed(1)} L ${x(validActual[0][0]).toFixed(1)} ${(top + plotH).toFixed(1)} Z`
    : "";

  useEffect(() => {
    if (dragIndex !== null || panning) {
      document.body.classList.add("is-dragging");
      return () => document.body.classList.remove("is-dragging");
    }
    return undefined;
  }, [dragIndex, panning]);

  // Attach non-passive wheel handler so zooming the graph doesn't scroll the page.
  useEffect(() => {
    if (!zoomable || !svgRef.current) return undefined;
    const el = svgRef.current;
    const onWheel = event => {
      if (!all.length) return;
      event.preventDefault();
      const { sx, t } = clientToSvg(event.clientX, event.clientY);
      if (sx < left || sx > width - right) return;
      const factor = event.deltaY < 0 ? 0.78 : 1.28;
      zoomAt(factor, Math.max(0, Math.min(maxTime, t)));
    };
    el.addEventListener("wheel", onWheel, { passive: false });
    return () => el.removeEventListener("wheel", onWheel);
  });

  function handlePointerDown(event) {
    if (event.button !== 0 && event.pointerType === "mouse") return;
    if (!svgRef.current) return;
    const { sx, sy } = clientToSvg(event.clientX, event.clientY);
    pointerDownPos.current = { clientX: event.clientX, clientY: event.clientY, sx, sy };
    didDrag.current = false;

    const hit = findNearestPoint(sx, sy);
    if (hit !== null) {
      event.preventDefault();
      window.getSelection?.()?.removeAllRanges();
      event.currentTarget.setPointerCapture?.(event.pointerId);
      if (onDragStart) onDragStart();
      setDragIndex(hit);
      setDragPeakTemp(computedMaxTemp);
      setDragPeakTime(computedMaxTime);
      setHoverPointIndex(hit);
      setHoverTime(points[hit][0]);
      return;
    }

    if (isZoomed && sx >= left && sx <= width - right && sy >= top && sy <= top + plotH) {
      event.preventDefault();
      event.currentTarget.setPointerCapture?.(event.pointerId);
      panStartRef.current = { clientX: event.clientX, start: domainStart, end: domainEnd };
      setPanning(true);
    }
  }

  function handlePointerMove(event) {
    if (!svgRef.current || !all.length) return;

    if (panning && panStartRef.current) {
      const rect = svgRef.current.getBoundingClientRect();
      const dxPx = event.clientX - panStartRef.current.clientX;
      const dxSvg = (dxPx / rect.width) * width;
      const dt = (dxSvg / plotW) * (panStartRef.current.end - panStartRef.current.start);
      didDrag.current = true;
      setViewWindow(clampWindow(panStartRef.current.start - dt, panStartRef.current.end - dt));
      return;
    }

    const { sx, sy, t, temp } = clientToSvg(event.clientX, event.clientY);

    if (dragIndex !== null && onPointDrag) {
      didDrag.current = true;
      const clampedTemp = Math.round(Math.max(0, Math.min(400, temp)));
      let clampedTime = Math.round(Math.max(0, Math.min(172800, t)));

      if (dragIndex === 0) {
        clampedTime = 0;
      } else {
        const minT = points[dragIndex - 1][0] + 1;
        const maxT = dragIndex < points.length - 1 ? points[dragIndex + 1][0] - 1 : 172800;
        clampedTime = Math.max(minT, Math.min(maxT, clampedTime));
      }

      // Immediately expand axis scale when approaching/exceeding the current max
      const neededMaxTemp = Math.max(100, Math.min(450, Math.ceil((clampedTemp + 20) / 50) * 50));
      if (neededMaxTemp > (dragPeakTemp || computedMaxTemp)) {
        setDragPeakTemp(neededMaxTemp);
      }
      if (clampedTime > (dragPeakTime || computedMaxTime)) {
        setDragPeakTime(clampedTime);
      }

      onPointDrag(dragIndex, clampedTime, clampedTemp);
      setHoverTime(clampedTime);
      return;
    }

    const nearest = findNearestPoint(sx, sy);
    setHoverPointIndex(nearest);

    const clamped = Math.max(left, Math.min(width - right, sx));
    setHoverTime(domainStart + ((clamped - left) / plotW) * domainSpan);
  }

  function handlePointerUp(event) {
    if (panning) {
      setPanning(false);
      panStartRef.current = null;
      pointerDownPos.current = null;
      return;
    }

    if (dragIndex !== null) {
      setDragIndex(null);
      setDragPeakTemp(null);
      setDragPeakTime(null);
      pointerDownPos.current = null;
      return;
    }

    // Left-click on empty plot space adds a new point
    if (
      onAddPoint &&
      canAddPoint &&
      !didDrag.current &&
      pointerDownPos.current &&
      svgRef.current
    ) {
      const dist = Math.hypot(
        event.clientX - pointerDownPos.current.clientX,
        event.clientY - pointerDownPos.current.clientY
      );
      const { sx, sy, t, temp } = clientToSvg(event.clientX, event.clientY);
      const insidePlot = sx >= left && sx <= width - right && sy >= top && sy <= top + plotH;
      if (dist < 6 && insidePlot && findNearestPoint(sx, sy) === null) {
        const newTime = Math.round(Math.max(1, Math.min(172800, t)));
        const newTemp = Math.round(Math.max(0, Math.min(400, temp)));
        onAddPoint(newTime, newTemp);
      }
    }

    pointerDownPos.current = null;
  }

  function handleContextMenu(event) {
    if (!onRemovePoint || !svgRef.current || points.length <= 2) return;
    const { sx, sy } = clientToSvg(event.clientX, event.clientY);
    const hit = findNearestPoint(sx, sy);
    if (hit !== null && hit > 0) {
      event.preventDefault();
      onRemovePoint(hit);
      setHoverPointIndex(null);
    }
  }

  const yTicks = [];
  for (let v = 0; v <= maxTemp; v += 50) {
    yTicks.push(v);
  }

  const xTicks = Array.from({ length: 7 }, (_, i) => domainStart + (domainSpan * i) / 6);

  const stageBands = stages
    ? [
        { name: "Preheat", from: 0, to: stages.preheatEnd, fill: "rgba(108,182,247,0.045)" },
        { name: "Soak", from: stages.preheatEnd, to: stages.soakEnd, fill: "rgba(179,152,250,0.05)" },
        { name: "Reflow", from: stages.soakEnd, to: stages.reflowEnd, fill: "rgba(245,176,65,0.055)" },
        { name: "Cool", from: stages.reflowEnd, to: maxTime, fill: "rgba(77,224,148,0.035)" }
      ].filter(b => Number.isFinite(b.from) && Number.isFinite(b.to) && b.to > Math.max(b.from, domainStart) && b.from < domainEnd)
    : [];

  const hoverTarget = hoverTime !== null ? interpolateSeries(validPoints, hoverTime, stepped) : null;
  const hoverActual = hoverTime !== null ? interpolateSeries(validActual, hoverTime, false) : null;

  const renderDots = showDots && (validPoints.length <= 40 || Boolean(onPointDrag));

  const graphClasses = [
    "graph",
    dragIndex !== null || panning
      ? "dragging"
      : hoverPointIndex !== null || isZoomed
        ? "over-point"
        : onAddPoint && canAddPoint
          ? "editable"
          : ""
  ]
    .filter(Boolean)
    .join(" ");

  return (
    <div className="graph-wrap">
      <div className="graph-head">
        <div className="legend">
          {validPoints.length > 0 && (
            <span className="legend-item purple">
              <span className="legend-swatch" />
              Target
            </span>
          )}
          {validActual.length > 0 && (
            <span className="legend-item ok">
              <span className="legend-swatch" />
              Actual
            </span>
          )}
          {liquidus > 0 && (
            <span className="legend-item warn">
              <span className="legend-swatch dashed" />
              Liquidus {liquidus}°C
            </span>
          )}
        </div>
        {zoomable && all.length > 0 && (
          <div className="graph-zoom">
            <span className="dim" style={{ fontSize: 11 }}>
              {isZoomed ? `${formatDuration(domainStart)} – ${formatDuration(domainEnd)}` : "Scroll to zoom"}
            </span>
            <button
              type="button"
              className="ghost graph-zoom-btn"
              onClick={() => zoomAt(0.7, domainStart + domainSpan / 2)}
              title="Zoom in"
            >
              +
            </button>
            <button
              type="button"
              className="ghost graph-zoom-btn"
              onClick={() => zoomAt(1.4, domainStart + domainSpan / 2)}
              disabled={!isZoomed}
              title="Zoom out"
            >
              −
            </button>
            {isZoomed && (
              <button
                type="button"
                className="ghost graph-zoom-btn"
                onClick={() => setViewWindow(null)}
              >
                Reset
              </button>
            )}
          </div>
        )}
        {!all.length && <span className="dim" style={{ fontSize: 12 }}>Waiting for samples</span>}
      </div>

      <svg
        ref={svgRef}
        viewBox={`0 0 ${width} ${height}`}
        className={graphClasses}
        role="img"
        aria-label={ariaLabel}
        onPointerDown={handlePointerDown}
        onPointerMove={handlePointerMove}
        onPointerUp={handlePointerUp}
        onPointerCancel={handlePointerUp}
        onDoubleClick={() => {
          if (zoomable && isZoomed) setViewWindow(null);
        }}
        onContextMenu={handleContextMenu}
        onPointerLeave={() => {
          if (dragIndex === null && !panning) {
            setHoverTime(null);
            setHoverPointIndex(null);
          }
        }}
        onDragStart={e => e.preventDefault()}
      >
        <desc>
          {validActual.length
            ? `Actual temperature series with ${validActual.length} samples.`
            : "Target profile curve."}
        </desc>

        <defs>
          <linearGradient id={`${uid.current}-grad`} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stopColor="#4de094" stopOpacity="0.22" />
            <stop offset="100%" stopColor="#4de094" stopOpacity="0" />
          </linearGradient>
          <clipPath id={`${uid.current}-clip`}>
            <rect x={zoomable ? left : left - 6} y={top - 6} width={zoomable ? plotW : plotW + 12} height={plotH + 12} />
          </clipPath>
        </defs>

        {stageBands.map(band => {
          const x1 = x(Math.max(domainStart, band.from));
          const x2 = x(Math.min(domainEnd, band.to));
          const bw = x2 - x1;
          return (
            <g key={band.name}>
              <rect x={x1} y={top} width={bw} height={plotH} fill={band.fill} />
              {bw > 48 && (
                <text
                  x={x1 + bw / 2}
                  y={top + 13}
                  textAnchor="middle"
                  fontSize="10"
                  fill="#7f948a"
                >
                  {band.name}
                </text>
              )}
            </g>
          );
        })}

        {liquidus > 0 && liquidus < maxTemp && (
          <rect
            x={left}
            y={top}
            width={plotW}
            height={Math.max(0, y(liquidus) - top)}
            fill="rgba(245, 176, 65, 0.06)"
          />
        )}

        {yTicks.map(val => (
          <g key={val}>
            <line x1={left} y1={y(val)} x2={width - right} y2={y(val)} stroke="#1d2722" />
            <text
              x={left - 8}
              y={y(val) + 4}
              textAnchor="end"
              fontSize="11"
              fontFamily="var(--mono)"
              fill="#7f948a"
            >
              {val}
            </text>
          </g>
        ))}

        {xTicks.map((t, i) => (
          <g key={i}>
            <line x1={x(t)} x2={x(t)} y1={top} y2={top + plotH} stroke="#161f1b" />
            <text
              x={x(t)}
              y={height - 10}
              textAnchor={i === 0 ? "start" : i === xTicks.length - 1 ? "end" : "middle"}
              fontSize="11"
              fontFamily="var(--mono)"
              fill="#7f948a"
            >
              {formatDuration(t)}
            </text>
          </g>
        ))}

        {liquidus > 0 && liquidus < maxTemp && (
          <line
            x1={left}
            x2={width - right}
            y1={y(liquidus)}
            y2={y(liquidus)}
            stroke="#f5b041"
            strokeDasharray="4 4"
            strokeOpacity="0.8"
          />
        )}

        <g clipPath={`url(#${uid.current}-clip)`}>
          {areaPath && <path d={areaPath} fill={`url(#${uid.current}-grad)`} />}

          {validPoints.length > 0 && (
            <path
              d={buildPath(validPoints, stepped)}
              fill="none"
              stroke="#b398fa"
              strokeWidth="2"
              strokeLinejoin="round"
            />
          )}

          {validActual.length > 0 && (
            <path
              d={buildPath(validActual)}
              fill="none"
              stroke="#4de094"
              strokeWidth="2"
              strokeLinejoin="round"
            />
          )}

          {hoverTime !== null && (
            <line
              x1={x(hoverTime)}
              x2={x(hoverTime)}
              y1={top}
              y2={top + plotH}
              stroke="#485c52"
              strokeDasharray="3 3"
            />
          )}

          {hoverTime !== null && dragIndex === null && hoverTarget !== null && (
            <circle cx={x(hoverTime)} cy={y(hoverTarget)} r="3.5" fill="#b398fa" opacity="0.85" />
          )}

          {hoverTime !== null && hoverActual !== null && (
            <circle cx={x(hoverTime)} cy={y(hoverActual)} r="3.5" fill="#4de094" />
          )}

          {renderDots && validPoints.map(([t, v], i) => {
            const active = dragIndex === i || hoverPointIndex === i;
            return (
              <circle
                key={i}
                cx={x(t)}
                cy={y(v)}
                r={active ? 5.5 : 4}
                fill={dragIndex === i ? "#ffffff" : "#b398fa"}
                stroke={active ? "#4de094" : "#0a0f0d"}
                strokeWidth="1.5"
              />
            );
          })}
        </g>
      </svg>

      {hoverTime !== null && (
        <div className="graph-tooltip">
          <span className="muted">{formatDuration(hoverTime)}</span>
          {hoverTarget !== null && <span className="purple">T {hoverTarget.toFixed(1)}°C</span>}
          {hoverActual !== null && <span className="ok">A {hoverActual.toFixed(1)}°C</span>}
        </div>
      )}
    </div>
  );
}

function Monitor({ status, history, onClearHistory, t }) {
  const temp = Number.isFinite(status.temperature) ? status.temperature.toFixed(1) : "—";
  const rate = Number.isFinite(status.rate)
    ? `${status.rate >= 0 ? "+" : ""}${status.rate.toFixed(2)} °C/s`
    : "—";

  return (
    <>
      <div className="hero-grid">
        <div className="hero-readout">
          <div>
            <div className="readout-label">{t("plateTemp")}</div>
            <div className={`readout-value ${status.sensorValid === false ? "err" : ""}`}>
              {temp}
              {Number.isFinite(status.temperature) && <span className="readout-unit">°C</span>}
            </div>
          </div>
          <div className="readout-sub">
            <span>{rate}</span>
            <span>{status.sensorValid === false ? t("sensorFault") : status.mode || t("idle")}</span>
          </div>
        </div>

        <div className="kpi-grid">
          <div className="kpi">
            <span className="kpi-label">{t("estSetpoint")}</span>
            <span className="kpi-value">
              {status.setpoint !== undefined ? `${status.setpoint} °C` : "—"}
            </span>
          </div>
          <div className="kpi">
            <span className="kpi-label">{t("target")}</span>
            <span className="kpi-value purple">{formatTemp(status.target)}</span>
          </div>
          <div className="kpi">
            <span className="kpi-label">{t("fan1")}</span>
            <span className="kpi-value blue">
              {status.fan1 !== undefined ? `${status.fan1}%` : "—"}
            </span>
          </div>
          <div className="kpi">
            <span className="kpi-label">{t("session")}</span>
            <span className="kpi-value">{status.state || "—"}</span>
          </div>
          <div className="kpi">
            <span className="kpi-label">{t("elapsed")}</span>
            <span className="kpi-value">{formatDuration((status.elapsedMs || 0) / 1000)}</span>
          </div>
          <div className="kpi">
            <span className="kpi-label">{t("tal")}</span>
            <span className="kpi-value warn">{formatDuration((status.talMs || 0) / 1000)}</span>
          </div>
        </div>
      </div>

      <section className="panel">
        <div className="panel-head">
          <h2>{t("liveTemp")}</h2>
          {history.length > 0 && (
            <button className="ghost" onClick={onClearHistory}>
              {t("clear")}
            </button>
          )}
        </div>
        <Graph
          actual={history}
          height={340}
          ariaLabel={t("liveTemp")}
        />
        <p className="footnote">{t("heatingNote")}</p>
      </section>
    </>
  );
}

function ProfilesView({ history, t }) {
  const [mode, setMode] = useState(0);
  const modes = [
    { id: 0, label: t("reflow") },
    { id: 1, label: t("bake") },
    { id: 2, label: t("deviceTest") }
  ];

  return (
    <>
      <div className="mode-tabs" role="tablist" aria-label={t("profiles")}>
        {modes.map(m => (
          <button
            key={m.id}
            role="tab"
            aria-selected={mode === m.id}
            className={`mode-tab ${mode === m.id ? "active" : ""}`}
            onClick={() => setMode(m.id)}
          >
            {m.label}
          </button>
        ))}
      </div>
      <ProfileEditor key={mode} mode={mode} liveHistory={history} t={t} />
    </>
  );
}

function newProfile(mode) {
  if (mode === 0) {
    return {
      id: -1,
      name: "New reflow profile",
      alloy: "Custom",
      mode: 0,
      liquidus: 183,
      preheatEnd: 30,
      soakEnd: 120,
      reflowEnd: 240,
      points: [
        [0, 25, 0, 0],
        [30, 100, 0, 0],
        [120, 150, 0, 0],
        [200, 235, 0, 0],
        [210, 235, 0, 0],
        [240, 183, 0, 0],
        [300, 40, 0, 0]
      ]
    };
  }
  if (mode === 1) {
    return {
      id: -1,
      name: "New bake profile",
      alloy: "",
      mode: 1,
      liquidus: 0,
      points: [
        [0, 60, 0, 0],
        [3600, 60, 0, 0]
      ]
    };
  }
  return {
    id: -1,
    name: "New test profile",
    alloy: "",
    mode: 2,
    liquidus: 0,
    points: [
      [0, 40, 0, 0],
      [120, 60, 0, 0],
      [240, 60, 0, 0]
    ]
  };
}

function ProfileEditor({ mode, liveHistory = [], t = k => k }) {
  const [profiles, setProfiles] = useState([]);
  const [profile, setProfile] = useState(newProfile(mode));
  const [past, setPast] = useState([]);
  const [future, setFuture] = useState([]);
  const [simple, setSimple] = useState(mode === 0);
  const [overlayLive, setOverlayLive] = useState(false);
  const [message, setMessage] = useState("");
  const [isError, setIsError] = useState(false);
  const [scale, setScale] = useState(100);
  const [confirmDelete, setConfirmDelete] = useState(false);

  const clone = obj => JSON.parse(JSON.stringify(obj));

  function pushUndo(snapshot = profile) {
    setPast(prev => [...prev.slice(-49), clone(snapshot)]);
    setFuture([]);
  }

  function undo() {
    if (!past.length) return;
    const previous = past[past.length - 1];
    setPast(prev => prev.slice(0, -1));
    setFuture(prev => [...prev, clone(profile)]);
    setProfile(previous);
    if (mode === 0 && previous.points.length !== 7) setSimple(false);
  }

  function redo() {
    if (!future.length) return;
    const next = future[future.length - 1];
    setFuture(prev => prev.slice(0, -1));
    setPast(prev => [...prev, clone(profile)]);
    setProfile(next);
    if (mode === 0 && next.points.length !== 7) setSimple(false);
  }

  useEffect(() => {
    function onKey(e) {
      const tag = document.activeElement?.tagName;
      if (tag === "INPUT" || tag === "SELECT" || tag === "TEXTAREA") return;
      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z") {
        e.preventDefault();
        if (e.shiftKey) redo();
        else undo();
      }
    }
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  });

  async function load() {
    const data = await request("/api/profiles");
    setProfiles(data.filter(p => p.mode === mode));
  }

  useEffect(() => {
    setProfile(newProfile(mode));
    setPast([]);
    setFuture([]);
    setSimple(mode === 0);
    setConfirmDelete(false);
    setMessage("");
    load().catch(e => {
      setMessage(e.message);
      setIsError(true);
    });
  }, [mode]);

  function update(field, value) {
    pushUndo();
    setProfile(p => ({ ...p, [field]: value }));
  }

  function changePoint(index, field, value) {
    pushUndo();
    const num = Number(value);
    setProfile(p => {
      const points = p.points.map(row => [...row]);
      points[index][field] = num;
      // Bake with 2 points is a single flat temperature hold.
      if (mode === 1 && points.length === 2 && field === 1) {
        points[0][1] = num;
        points[1][1] = num;
      }
      if (
        simple &&
        mode === 0 &&
        field === 1 &&
        points.length === 7 &&
        (index === 3 || index === 4)
      ) {
        points[3][1] = num;
        points[4][1] = num;
      }
      const next = { ...p, points };
      if (simple && mode === 0 && points.length === 7) {
        next.preheatEnd = points[1][0];
        next.soakEnd = points[2][0];
        next.reflowEnd = points[5][0];
      }
      return next;
    });
  }

  function dragPoint(index, newTime, newTemp) {
    setProfile(p => {
      const points = p.points.map(row => [...row]);
      points[index][0] = newTime;
      points[index][1] = newTemp;
      // Bake with 2 points stays flat at one temperature.
      if (mode === 1 && points.length === 2) {
        points[0][1] = newTemp;
        points[1][1] = newTemp;
      }
      if (
        simple &&
        mode === 0 &&
        points.length === 7 &&
        (index === 3 || index === 4)
      ) {
        points[3][1] = newTemp;
        points[4][1] = newTemp;
      }
      const next = { ...p, points };
      if (simple && mode === 0 && points.length === 7) {
        next.preheatEnd = points[1][0];
        next.soakEnd = points[2][0];
        next.reflowEnd = points[5][0];
      }
      return next;
    });
  }

  function addPointAt(newTime, newTemp) {
    if (profile.points.length >= 24) return;
    pushUndo();
    setProfile(p => {
      const points = p.points.map(row => [...row]);
      let t = newTime;
      while (points.some(pt => pt[0] === t) && t < 172800) {
        t += 1;
      }
      if (points.some(pt => pt[0] === t)) return p;
      points.push([t, newTemp, 0, 0]);
      points.sort((a, b) => a[0] - b[0]);
      return { ...p, points };
    });
    if (mode === 0 && simple) {
      setSimple(false);
    }
  }

  function removePointAt(index) {
    if (index <= 0 || profile.points.length <= 2) return;
    pushUndo();
    setProfile(p => ({
      ...p,
      points: p.points.filter((_, idx) => idx !== index)
    }));
    if (mode === 0 && simple) {
      setSimple(false);
    }
  }

  function isCellInvalid(index, field) {
    const pt = profile.points[index];
    if (!pt) return false;
    const val = pt[field] ?? 0;
    if (field === 0) {
      if (!Number.isInteger(val) || val < 0 || val > 172800) return true;
      if (index === 0 && val !== 0) return true;
      if (index > 0 && val <= profile.points[index - 1][0]) return true;
      return false;
    }
    if (field === 1) {
      return !Number.isFinite(val) || val < 0 || val > 400;
    }
    return val < 0 || val > 100;
  }

  function selectProfile(id) {
    setConfirmDelete(false);
    setPast([]);
    setFuture([]);
    if (Number(id) === -1) {
      setProfile(newProfile(mode));
      setSimple(mode === 0);
      setMessage("");
      return;
    }
    const found = profiles.find(p => p.id === Number(id));
    if (!found) return;
    setProfile(clone(found));
    setSimple(
      mode === 0 &&
        found.points.length === 7 &&
        found.points[3][1] === found.points[4][1]
    );
    setScale(100);
    setMessage("");
  }

  function duplicate() {
    setConfirmDelete(false);
    setProfile(p => ({
      ...p,
      id: -1,
      factory: false,
      name: p.name.slice(0, 25) + " copy"
    }));
    setMessage("Editing a new copy. Click Save to store it.");
    setIsError(false);
  }

  function validate(p) {
    if (!p.name.trim()) return "Enter a profile name.";
    if (p.points.length < 2 || p.points.length > 24) return "Use between 2 and 24 points.";
    if (p.points[0][0] !== 0) return "The first point must start at 0 s.";

    for (let i = 0; i < p.points.length; i++) {
      const [t, v, f1, f2] = p.points[i];
      if (!Number.isInteger(t) || t < 0 || t > 172800) return `Invalid time at point ${i + 1}.`;
      if (i && t <= p.points[i - 1][0]) return `Point ${i + 1} time must exceed point ${i}.`;
      if (!Number.isFinite(v) || v < 0 || v > 400) return `Point ${i + 1} temp must be 0–400 °C.`;
      if (f1 < 0 || f1 > 100 || f2 < 0 || f2 > 100) return `Point ${i + 1} fan must be 0–100%.`;
    }

    if (mode === 0) {
      if (
        !(
          p.preheatEnd > 0 &&
          p.preheatEnd < p.soakEnd &&
          p.soakEnd < p.reflowEnd &&
          p.reflowEnd < p.points[p.points.length - 1][0]
        )
      ) {
        return "Check reflow stage boundaries.";
      }
    }
    return "";
  }

  async function save() {
    try {
      const problem = validate(profile);
      if (problem) throw new Error(problem);
      const result = await request("/api/profiles", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(profile)
      });
      setProfile(p => ({ ...p, id: result.id, factory: false }));
      setMessage("Saved to device flash.");
      setIsError(false);
      await load();
    } catch (e) {
      setMessage(e.message);
      setIsError(true);
    }
  }

  async function remove() {
    try {
      await request(`/api/profiles?id=${profile.id}`, { method: "DELETE" });
      setConfirmDelete(false);
      setProfile(newProfile(mode));
      setMessage("Profile deleted.");
      setIsError(false);
      await load();
    } catch (e) {
      setMessage(e.message);
      setIsError(true);
    }
  }

  function applyScale() {
    const mult = Number(scale) / 100;
    if (!Number.isFinite(mult) || mult < 0.25 || mult > 4) {
      setMessage("Time scaling must be 25–400%.");
      setIsError(true);
      return;
    }
    pushUndo();
    setProfile(p => ({
      ...p,
      points: p.points.map(([t, v, f1, f2]) => [Math.round(t * mult), v, f1, f2]),
      preheatEnd: Math.round((p.preheatEnd || 0) * mult),
      soakEnd: Math.round((p.soakEnd || 0) * mult),
      reflowEnd: Math.round((p.reflowEnd || 0) * mult)
    }));
    setScale(100);
  }

  function exportProfile() {
    const blob = new Blob([JSON.stringify(profile, null, 2)], { type: "application/json" });
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = `${profile.name.toLowerCase().replace(/[^a-z0-9]+/g, "-") || "profile"}.json`;
    a.click();
    URL.revokeObjectURL(url);
  }

  async function importProfile(event) {
    try {
      const file = event.target.files[0];
      event.target.value = "";
      if (!file) return;
      if (file.size > 8192) throw new Error("Profile exceeds 8 KB.");
      const p = JSON.parse(await file.text());
      if (p.mode !== mode || !Array.isArray(p.points)) {
        throw new Error("Profile type does not match this tab.");
      }
      p.id = -1;
      p.factory = false;
      const problem = validate(p);
      if (problem) throw new Error(problem);
      setProfile(p);
      setSimple(false);
      setMessage("Imported. Review and click Save.");
      setIsError(false);
    } catch (e) {
      setMessage(e.message);
      setIsError(true);
    }
  }

  const peak = Math.max(...profile.points.map(p => p[1]));
  const duration = profile.points[profile.points.length - 1][0];
  const canDelete = !profile.factory && profile.id !== -1;

  return (
    <>
      {message && (
        <div
          className={`alert ${isError ? "error" : ""}`}
          role={isError ? "alert" : "status"}
          aria-live="polite"
        >
          {message}
        </div>
      )}

      <section className="panel">
        <div className="editor-bar">
          <label className="field editor-select">
            {t("profile")}
            <select
              value={profile.id ?? -1}
              onChange={e => selectProfile(e.target.value)}
            >
              <option value="-1">Unsaved custom profile</option>
              {profiles.map(p => (
                <option value={p.id} key={p.id}>
                  {p.name}{p.factory ? " (Factory)" : ""}
                </option>
              ))}
            </select>
          </label>

          <div className="actions">
            <button
              className="secondary"
              onClick={() => {
                setProfile(newProfile(mode));
                setSimple(mode === 0);
                setConfirmDelete(false);
              }}
            >
              {t("newBtn")}
            </button>
            <button className="secondary" onClick={duplicate}>
              {t("duplicate")}
            </button>
            <button className="secondary" onClick={exportProfile}>
              {t("exportBtn")}
            </button>
            <label className="file-btn">
              {t("importJson")}
              <input
                className="sr-only"
                type="file"
                accept=".json"
                onChange={importProfile}
              />
            </label>
            {canDelete && !confirmDelete && (
              <button className="danger" onClick={() => setConfirmDelete(true)}>
                {t("deleteBtn")}
              </button>
            )}
            {canDelete && confirmDelete && (
              <>
                <button className="danger-solid" onClick={remove}>
                  {t("confirmDelete")}
                </button>
                <button className="secondary" onClick={() => setConfirmDelete(false)}>
                  {t("cancel")}
                </button>
              </>
            )}
            <button className="primary" disabled={profile.factory} onClick={save}>
              {t("save")}
            </button>
          </div>
        </div>

        {profile.factory && (
          <p className="warn-text">
            Factory profiles are read-only. Click Duplicate to create an editable copy.
          </p>
        )}
      </section>

      <section className="panel">
        <div className="panel-head">
          <h2>{t("pointsMeta")}</h2>
          {mode === 0 && (
            <button
              className="secondary"
              disabled={!simple && profile.points.length !== 7}
              onClick={() => setSimple(!simple)}
            >
              {simple ? "Advanced table" : "Simple stages"}
            </button>
          )}
        </div>

          <div className="fields">
            <label className="field">
              NAME
              <input
                maxLength={32}
                value={profile.name}
                onChange={e => update("name", e.target.value)}
              />
            </label>
            {mode === 0 && (
              <>
                <label className="field">
                  ALLOY
                  <input
                    maxLength={32}
                    value={profile.alloy}
                    onChange={e => update("alloy", e.target.value)}
                  />
                </label>
                <label className="field">
                  LIQUIDUS (°C)
                  <input
                    type="number"
                    value={profile.liquidus}
                    onChange={e => update("liquidus", Number(e.target.value))}
                  />
                </label>
              </>
            )}
          </div>

          {mode === 0 && simple && profile.points.length === 7 ? (
            <div className="table-scroll">
              <table className="profile-grid">
                <thead>
                  <tr>
                    <th>STAGE</th>
                    {STAGE_NAMES.map(name => (
                      <th key={name}>{name}</th>
                    ))}
                  </tr>
                </thead>
                <tbody>
                  {[0, 1].map(field => (
                    <tr key={field}>
                      <td>{field === 0 ? "Time (s)" : "Temp (°C)"}</td>
                      {profile.points.map((pt, i) => (
                        <td key={i}>
                          <input
                            type="number"
                            className={isCellInvalid(i, field) ? "input-error" : ""}
                            aria-label={`${STAGE_NAMES[i]} ${field === 0 ? "time seconds" : "temperature celsius"}`}
                            value={pt[field]}
                            disabled={field === 0 && i === 0}
                            onChange={e => changePoint(i, field, e.target.value)}
                          />
                        </td>
                      ))}
                    </tr>
                  ))}
                </tbody>
              </table>
              <p className="footnote">Reflow start and end temperatures are linked in simple mode.</p>
            </div>
          ) : (
            <>
              <div className="table-scroll">
                <table>
                  <thead>
                    <tr>
                      <th>#</th>
                      <th>TIME (S)</th>
                      <th>TEMP (°C)</th>
                      <th>FAN 1 %</th>
                      <th>FAN 2 %</th>
                      <th />
                    </tr>
                  </thead>
                  <tbody>
                    {profile.points.map((pt, i) => (
                      <tr key={i}>
                        <td className="mono dim">{i + 1}</td>
                        {[0, 1, 2, 3].map(field => (
                          <td key={field}>
                            <input
                              type="number"
                              className={isCellInvalid(i, field) ? "input-error" : ""}
                              aria-label={`Point ${i + 1} ${["time", "temp", "fan 1", "fan 2"][field]}`}
                              value={pt[field] ?? 0}
                              disabled={field === 0 && i === 0}
                              onChange={e => changePoint(i, field, e.target.value)}
                            />
                          </td>
                        ))}
                        <td>
                          <button
                            className="ghost"
                            disabled={i === 0 || profile.points.length <= 2}
                            onClick={() =>
                              update(
                                "points",
                                profile.points.filter((_, idx) => idx !== i)
                              )
                            }
                          >
                            Remove
                          </button>
                        </td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>

              <button
                className="secondary"
                disabled={profile.points.length >= 24}
                onClick={() => {
                  const last = profile.points[profile.points.length - 1];
                  update("points", [...profile.points, [last[0] + 60, last[1], 0, 0]]);
                }}
              >
                + Add point
              </button>

              {mode === 0 && (
                <div className="fields" style={{ marginTop: 16, marginBottom: 0 }}>
                  {[
                    ["preheatEnd", "PREHEAT END (S)"],
                    ["soakEnd", "SOAK END (S)"],
                    ["reflowEnd", "REFLOW END (S)"]
                  ].map(([field, label]) => (
                    <label className="field" key={field}>
                      {label}
                      <input
                        type="number"
                        value={profile[field]}
                        onChange={e => update(field, Number(e.target.value))}
                      />
                    </label>
                  ))}
                </div>
              )}
            </>
          )}

          <div className="scale-row">
            <label className="field" htmlFor={`scale-${mode}`}>
              TIME SCALE %
            </label>
            <input
              id={`scale-${mode}`}
              type="number"
              min="25"
              max="400"
              value={scale}
              onChange={e => setScale(e.target.value)}
            />
            <button className="secondary" onClick={applyScale}>
              Apply
            </button>
          </div>
      </section>

      <section className="panel">
        <div className="panel-head">
          <h2>{t("preview")}</h2>
          <div className="actions" style={{ gap: 10 }}>
            {liveHistory.length > 0 && (
              <button
                className={overlayLive ? "secondary" : "ghost"}
                onClick={() => setOverlayLive(!overlayLive)}
              >
                {overlayLive ? t("hideLive") : t("overlayLive")}
              </button>
            )}
            <span className="dim" style={{ fontSize: 12 }}>
              {t("dragHint")}
            </span>
            <div className="history-btns">
              <button
                className="icon-btn"
                title="Undo (Ctrl+Z)"
                aria-label="Undo"
                disabled={!past.length}
                onClick={undo}
              >
                <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" strokeWidth="1.5" strokeLinecap="round" strokeLinejoin="round">
                  <path d="M5.5 4 2.5 7l3 3" />
                  <path d="M3 7h6.5a3.5 3.5 0 0 1 0 7H8" />
                </svg>
              </button>
              <button
                className="icon-btn"
                title="Redo (Ctrl+Shift+Z)"
                aria-label="Redo"
                disabled={!future.length}
                onClick={redo}
              >
                <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" strokeWidth="1.5" strokeLinecap="round" strokeLinejoin="round">
                  <path d="M10.5 4 13.5 7l-3 3" />
                  <path d="M13 7H6.5a3.5 3.5 0 0 0 0 7H8" />
                </svg>
              </button>
            </div>
          </div>
        </div>
        <Graph
          points={profile.points}
          actual={overlayLive ? liveHistory : []}
          liquidus={profile.liquidus || 0}
          stepped={mode !== 0}
          stages={
            mode === 0
              ? {
                  preheatEnd: profile.preheatEnd,
                  soakEnd: profile.soakEnd,
                  reflowEnd: profile.reflowEnd
                }
              : null
          }
          height={320}
          ariaLabel={`Preview of ${profile.name}`}
          onPointDrag={dragPoint}
          onDragStart={() => pushUndo()}
          onAddPoint={addPointAt}
          onRemovePoint={removePointAt}
          canAddPoint={profile.points.length < 24}
        />
        <div className="stat-strip">
          <div className="stat-cell">
            <div className="kpi-label">{t("peak")}</div>
            <div className="kpi-value purple">{peak} °C</div>
          </div>
          <div className="stat-cell">
            <div className="kpi-label">{t("duration")}</div>
            <div className="kpi-value">{formatDuration(duration)}</div>
          </div>
          <div className="stat-cell">
            <div className="kpi-label">{t("points")}</div>
            <div className="kpi-value">{profile.points.length}</div>
          </div>
        </div>
        <p className="footnote">
          Fan values are stored as profile metadata.
        </p>
      </section>
    </>
  );
}

function parseSessionCsv(text) {
  const meta = {};
  const actual = [];
  const target = [];
  let peak = -Infinity;
  let duration = 0;

  for (const rawLine of text.split(/\r?\n/)) {
    const line = rawLine.trim();
    if (!line) continue;
    if (line.startsWith("#")) {
      const idx = line.indexOf("=");
      if (idx > 0) meta[line.slice(1, idx).trim()] = line.slice(idx + 1).trim();
      continue;
    }
    if (line.startsWith("elapsed_ms")) continue;
    const cols = line.split(",");
    const t = Number(cols[0]) / 1000;
    const meas = Number(cols[3]);
    const tgt = Number(cols[4]);
    if (Number.isFinite(t)) {
      duration = Math.max(duration, t);
      if (Number.isFinite(meas)) {
        actual.push([t, meas]);
        peak = Math.max(peak, meas);
      }
      if (Number.isFinite(tgt)) {
        target.push([t, tgt]);
      }
    }
  }

  return {
    meta,
    actual,
    target,
    peak: Number.isFinite(peak) ? peak : null,
    duration
  };
}

function Sessions({ t = k => k }) {
  const [logs, setLogs] = useState([]);
  const [error, setError] = useState("");
  const [selectedId, setSelectedId] = useState(null);
  const [preview, setPreview] = useState(null);
  const [loading, setLoading] = useState(false);

  function refreshLogs() {
    setError("");
    request("/api/logs")
      .then(setLogs)
      .catch(e => setError(e.message));
  }

  useEffect(() => {
    refreshLogs();
  }, []);

  async function openSession(id) {
    setSelectedId(id);
    setLoading(true);
    setError("");
    try {
      const res = await fetch(`/api/log?id=${id}`, {
        cache: "no-store",
        credentials: "same-origin"
      });
      if (!res.ok) throw new Error(await res.text());
      setPreview(parseSessionCsv(await res.text()));
    } catch (e) {
      setPreview(null);
      setError(e.message);
    } finally {
      setLoading(false);
    }
  }

  return (
    <>
      {error && (
        <div className="alert error" role="alert">
          {error}
        </div>
      )}

      {selectedId !== null && (
        <section className="panel">
          <div className="panel-head">
            <h2>
              Session #{selectedId}
              {preview?.meta?.profile ? ` — ${preview.meta.profile}` : ""}
            </h2>
            <div className="actions">
              <a className="file-btn" href={`/api/log?id=${selectedId}`}>
                {t("downloadCsv")}
              </a>
              <button
                className="ghost"
                onClick={() => {
                  setSelectedId(null);
                  setPreview(null);
                }}
              >
                {t("close")}
              </button>
            </div>
          </div>

          {loading ? (
            <p className="muted">Loading session data...</p>
          ) : preview ? (
            <>
              <div className="kpi-row">
                <div className="kpi">
                  <span className="kpi-label">MODE</span>
                  <span className="kpi-value">{preview.meta.mode || "—"}</span>
                </div>
                <div className="kpi">
                  <span className="kpi-label">PEAK</span>
                  <span className="kpi-value ok">{formatTemp(preview.peak)}</span>
                </div>
                <div className="kpi">
                  <span className="kpi-label">DURATION</span>
                  <span className="kpi-value">{formatDuration(preview.duration)}</span>
                </div>
                <div className="kpi">
                  <span className="kpi-label">SAMPLES</span>
                  <span className="kpi-value">{preview.actual.length}</span>
                </div>
              </div>
              <Graph
                key={selectedId}
                actual={preview.actual}
                points={preview.target}
                showDots={false}
                zoomable
                ariaLabel={`Session ${selectedId} temperature log`}
              />
            </>
          ) : null}
        </section>
      )}

      <section className="panel">
        <div className="panel-head">
          <h2>{t("recordedSessions")}</h2>
          <button className="ghost" onClick={refreshLogs}>
            {t("refresh")}
          </button>
        </div>

        {!logs.length ? (
          <p className="muted" style={{ margin: 0 }}>{t("noSessions")}</p>
        ) : (
          <div className="table-scroll">
            <table>
              <thead>
                <tr>
                  <th>SESSION</th>
                  <th>PREVIEW</th>
                  <th>DOWNLOAD</th>
                </tr>
              </thead>
              <tbody>
                {logs.map(id => (
                  <tr
                    key={id}
                    className={`session-row ${selectedId === id ? "active" : ""}`}
                    onClick={() => openSession(id)}
                  >
                    <td className="mono">#{id}</td>
                    <td>
                      <button
                        className="ghost"
                        onClick={e => {
                          e.stopPropagation();
                          openSession(id);
                        }}
                      >
                        {t("viewGraph")}
                      </button>
                    </td>
                    <td>
                      <a
                        href={`/api/log?id=${id}`}
                        onClick={e => e.stopPropagation()}
                      >
                        CSV
                      </a>
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        )}
      </section>
    </>
  );
}

function Diagnostics({ status, t = k => k }) {
  const groups = [
    {
      title: "Sensor",
      rows: [
        ["Sensor valid", status.sensorValid ? "Yes" : "No"],
        ["Raw temperature", formatTemp(status.raw)],
        ["Filtered temperature", formatTemp(status.filtered)],
        ["Calibrated temperature", formatTemp(status.temperature)]
      ]
    },
    {
      title: "Runtime",
      rows: [
        ["Mode", status.mode || "—"],
        ["State", status.state || "—"],
        ["Simulated", status.simulated ? "Yes" : "No"],
        ["Fan 1 output", `${status.fan1 ?? 0}%`]
      ]
    },
    {
      title: "System",
      rows: [
        ["Firmware", status.version || "—"],
        ["Filesystem", status.storage ? "Mounted" : "Unavailable"],
        ["Free storage", `${((status.freeBytes || 0) / 1024).toFixed(0)} KB`]
      ]
    }
  ];

  return (
    <div className="diag-grid">
      {groups.map(group => (
        <section className="panel" key={group.title} style={{ marginBottom: 0 }}>
          <div className="panel-head">
            <h2>{group.title}</h2>
          </div>
          <table>
            <tbody>
              {group.rows.map(([label, value]) => (
                <tr key={label}>
                  <td className="muted">{label}</td>
                  <td className="mono" style={{ textAlign: "right" }}>{value}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </section>
      ))}
    </div>
  );
}

function Firmware({ status, t = k => k }) {
  const [file, setFile] = useState(null);
  const [drag, setDrag] = useState(false);
  const [confirming, setConfirming] = useState(false);
  const [progress, setProgress] = useState(0);
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState("");
  const [isError, setIsError] = useState(false);

  function pickFile(f) {
    if (!f) return;
    setFile(f);
    setConfirming(false);
    setMessage("");
    setIsError(false);
  }

  function upload() {
    if (!file) return;
    setConfirming(false);

    const form = new FormData();
    form.append("firmware", file, file.name);

    const xhr = new XMLHttpRequest();
    xhr.open("POST", "/api/update");

    xhr.upload.onprogress = e => {
      if (e.lengthComputable) {
        setProgress(Math.round((e.loaded / e.total) * 100));
      }
    };

    xhr.onload = () => {
      setBusy(false);
      if (xhr.status === 200) {
        setProgress(100);
        setIsError(false);
        setMessage("Firmware installed. Rebooting — reload this page in about 20 seconds.");
      } else {
        setIsError(true);
        setMessage(xhr.responseText || "Update failed.");
      }
    };

    xhr.onerror = () => {
      setBusy(false);
      setIsError(true);
      setMessage("Connection lost during upload.");
    };

    setBusy(true);
    setProgress(0);
    setIsError(false);
    setMessage("Uploading firmware...");
    xhr.send(form);
  }

  return (
    <section className="panel" style={{ maxWidth: 680 }}>
      <div className="panel-head">
        <h2>{t("otaTitle")}</h2>
        <span className="pill pill-mono">{status.version || "—"}</span>
      </div>

      {message && (
        <div
          className={`alert ${isError ? "error" : ""}`}
          role={isError ? "alert" : "status"}
          aria-live="polite"
        >
          {message}
        </div>
      )}

      <p className="muted" style={{ margin: 0 }}>
        Select <span className="code">LRC-&lt;version&gt;.bin</span> from Releases or{" "}
        <span className="code">main.ino.bin</span> from Arduino IDE (Sketch → Export Compiled Binary).
      </p>

      <label
        className={`dropzone ${drag ? "drag" : ""}`}
        onDragOver={e => {
          e.preventDefault();
          setDrag(true);
        }}
        onDragLeave={() => setDrag(false)}
        onDrop={e => {
          e.preventDefault();
          setDrag(false);
          pickFile(e.dataTransfer.files[0]);
        }}
      >
        <input
          className="sr-only"
          type="file"
          accept=".bin"
          disabled={busy}
          onChange={e => pickFile(e.target.files[0])}
        />
        {file ? (
          <>
            <span className="dropzone-name">{file.name}</span>
            <span>{(file.size / 1024).toFixed(0)} KB — click to choose a different file</span>
          </>
        ) : (
          <>
            <span>Drop firmware .bin here or click to browse</span>
            <span className="dim">Do not pick bootloader, partitions, or merged images</span>
          </>
        )}
      </label>

      <div className="actions">
        {!confirming ? (
          <button
            className="primary"
            disabled={!file || busy}
            onClick={() => setConfirming(true)}
          >
            {busy ? `Uploading ${progress}%` : t("installFw")}
          </button>
        ) : (
          <>
            <button className="primary" onClick={upload}>
              {t("confirmInstall")}
            </button>
            <button className="secondary" onClick={() => setConfirming(false)}>
              {t("cancel")}
            </button>
          </>
        )}
      </div>

      {busy && (
        <div className="progress" role="progressbar" aria-valuenow={progress} aria-valuemin={0} aria-valuemax={100}>
          <div style={{ width: `${progress}%` }} />
        </div>
      )}

      <p className="warn-text">
        Stop any active session first. Do not power off during the upload. Use only on a trusted network.
      </p>
    </section>
  );
}

function App() {
  const [page, setPage] = useState("monitor");
  const [status, setStatus] = useState({});
  const [connected, setConnected] = useState(false);
  const [history, setHistory] = useState([]);
  const [lang, setLang] = useState("en");

  const t = useT(lang);

  useEffect(() => {
    let alive = true;
    let timer;

    async function poll() {
      if (document.hidden) {
        if (alive) timer = setTimeout(poll, 1500);
        return;
      }
      try {
        const data = await request("/api/status");
        if (!alive) return;
        setStatus(data);
        setConnected(true);
        if (Number.isInteger(data.theme)) {
          document.documentElement.dataset.theme = THEME_NAMES[data.theme % 5] || "green";
        }
        if (Number.isInteger(data.lang)) {
          const code = LANG_CODES[data.lang % 5] || "en";
          setLang(code);
          document.documentElement.lang = code;
        }
        if (Number.isFinite(data.temperature)) {
          setHistory(prev =>
            [...prev, [Date.now() / 1000, data.temperature]].slice(-600)
          );
        }
      } catch {
        if (alive) setConnected(false);
      }
      if (alive) timer = setTimeout(poll, 1000);
    }

    function onVisibility() {
      if (!document.hidden && alive) {
        clearTimeout(timer);
        poll();
      }
    }

    document.addEventListener("visibilitychange", onVisibility);
    poll();
    return () => {
      alive = false;
      clearTimeout(timer);
      document.removeEventListener("visibilitychange", onVisibility);
    };
  }, []);

  const normalizedHistory = history.map(([t0, v]) => [t0 - history[0][0], v]);
  const title = t(page);
  const clearHistory = () => setHistory([]);

  return (
    <div className="layout">
      <aside className="sidebar">
        <div className="brand-wrap">
          <div className="brand">LYRION</div>
          <div className="subtitle">Reflow Control</div>
        </div>

        <nav className="navigation" aria-label="Primary">
          {NAV_GROUPS.map(group => (
            <React.Fragment key={group.label}>
              <div className="nav-group">{t("control")}</div>
              {group.items.map(item => (
                <button
                  key={item.id}
                  className={`nav-item ${page === item.id ? "active" : ""}`}
                  aria-current={page === item.id ? "page" : undefined}
                  onClick={() => setPage(item.id)}
                >
                  <Icon name={item.icon} />
                  <span>{t(item.id)}</span>
                </button>
              ))}
            </React.Fragment>
          ))}
        </nav>

        <div className="sidebar-status">
          <span className="sidebar-temp">{formatTemp(status.temperature)}</span>
          <span className="sidebar-state">{status.state || "—"}</span>
        </div>
      </aside>

      <main className="content">
        <header className="topbar">
          <div className="topbar-left">
            <h1>{title}</h1>
          </div>
          <div className="topbar-right">
            {page !== "monitor" && Number.isFinite(status.temperature) && (
              <span className="pill pill-mono">
                {status.temperature.toFixed(1)} °C
              </span>
            )}
            <span className={`pill ${connected ? "ok" : "err"}`}>
              <span className="dot" />
              {connected ? t("connected") : t("offline")}
            </span>
          </div>
        </header>

        {page === "monitor" && (
          <Monitor
            status={status}
            history={normalizedHistory}
            onClearHistory={clearHistory}
            t={t}
          />
        )}
        {page === "profiles" && <ProfilesView history={normalizedHistory} t={t} />}
        {page === "sessions" && <Sessions t={t} />}
        {page === "system" && (
          <>
            <Diagnostics status={status} t={t} />
            <div style={{ marginTop: 16 }}>
              <Firmware status={status} t={t} />
            </div>
          </>
        )}
      </main>
    </div>
  );
}

createRoot(document.getElementById("root")).render(<App />);
