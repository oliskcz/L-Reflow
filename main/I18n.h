#pragma once

#include <Arduino.h>

enum class Lang : uint8_t {
  EN = 0,
  ES = 1,
  RU = 2,
  ZH = 3,
  SK = 4
};

constexpr uint8_t LANG_COUNT = 5;

enum class TextId : uint8_t {
  TITLE_HOME,
  REFLOW,
  BAKE,
  MANUAL,
  LIVE_GRAPH,
  TOOLS,
  SYSTEM,
  PREHEATER,
  DEVICE_TEST,
  SIMULATION,
  FAN_CONTROL,
  CALIBRATION,
  TEMP_CALIBRATION,
  STOCK_SYNC,
  HISTORY,
  SETUP_WIFI,
  WIFI,
  SETTINGS,
  THEME,
  BRIGHTNESS,
  FOOTER_HINTS,
  LANGUAGE,
  POST_RUN_FAN,
  DEVICE_INFO,
  UPDATE_FIRMWARE,
  FIRMWARE,
  INIT_STORAGE,
  RESET_CALIBRATION,
  PLATE_TEMP,
  SENSOR_FAULT,
  SENSOR_OK,
  RATE,
  FAN,
  ON,
  OFF,
  ONLINE,
  OFFLINE,
  CONNECTED,
  SETUP,
  SETUP_ACTIVE,
  STABLE,
  WAIT,
  SENDING,
  SYNCHRONIZED,
  COMPLETE,
  STOPPED,
  FAULT,
  LOGGING,
  NO_LOG,
  TRACK_ONLY,
  SIM_MODE,
  SESSION_LOGS,
  SYSTEM_INFO,
  USB_UPDATE,
  HINT_NAV,
  HINT_SELECT,
  HINT_CYCLE,
  HINT_BACK,
  HINT_BACK_STOP,
  HINT_BACK_CANCEL,
  HINT_BACK_PROFILES,
  HINT_UPDN_PROFILE,
  HINT_UPDN_TEMP,
  HINT_UPDN_TIME,
  HINT_UPDN_ADJ,
  HINT_UP_ON,
  HINT_DOWN_OFF,
  HINT_UP_CONNECT,
  HINT_OK_START,
  HINT_OK_SIMULATE,
  HINT_OK_ADJUST,
  HINT_OK_SEND,
  HINT_OK_SAVE,
  HINT_OK_RESET,
  HINT_OK_ERASE,
  HINT_OK_VERIFY,
  HINT_OK_PREVIEW,
  HINT_OK_SETUP
};

inline const char* langCode(uint8_t index) {
  switch (index % LANG_COUNT) {
    case 1: return "ES";
    case 2: return "RU";
    case 3: return "ZH";
    case 4: return "SK";
    default: return "EN";
  }
}

inline const char* tr(uint8_t lang, TextId id) {
  uint8_t l = lang % LANG_COUNT;

  switch (id) {
    case TextId::TITLE_HOME: {
      static const char* const s[] = { "Lyrion Reflow", "Lyrion Reflow", "Lyrion Reflow", "Lyrion Reflow", "Lyrion Reflow" };
      return s[l];
    }
    case TextId::REFLOW: {
      static const char* const s[] = { "Reflow", "Reflujo", "Пайка", "回流焊", "Pretavenie" };
      return s[l];
    }
    case TextId::BAKE: {
      static const char* const s[] = { "Bake", "Hornear", "Сушка", "烘烤", "Sušenie" };
      return s[l];
    }
    case TextId::MANUAL: {
      static const char* const s[] = { "Manual", "Manual", "Ручной", "手动", "Manuál" };
      return s[l];
    }
    case TextId::LIVE_GRAPH: {
      static const char* const s[] = { "Live Graph", "Gráfico", "График", "实时曲线", "Živý graf" };
      return s[l];
    }
    case TextId::TOOLS: {
      static const char* const s[] = { "Tools", "Herramientas", "Инструменты", "工具", "Nástroje" };
      return s[l];
    }
    case TextId::SYSTEM: {
      static const char* const s[] = { "System", "Sistema", "Система", "系统", "Systém" };
      return s[l];
    }
    case TextId::PREHEATER: {
      static const char* const s[] = { "Preheater", "Precalentar", "Преднагрев", "预热", "Predohrev" };
      return s[l];
    }
    case TextId::DEVICE_TEST: {
      static const char* const s[] = { "Device Test", "Prueba", "Тест", "设备测试", "Test" };
      return s[l];
    }
    case TextId::SIMULATION: {
      static const char* const s[] = { "Simulation", "Simulación", "Симуляция", "模拟", "Simulácia" };
      return s[l];
    }
    case TextId::FAN_CONTROL: {
      static const char* const s[] = { "Fan Control", "Ventilador", "Вентилятор", "风扇控制", "Ventilátor" };
      return s[l];
    }
    case TextId::CALIBRATION: {
      static const char* const s[] = { "Calibration", "Calibración", "Калибровка", "校准", "Kalibrácia" };
      return s[l];
    }
    case TextId::TEMP_CALIBRATION: {
      static const char* const s[] = { "Temp Calib", "Cal. temp.", "Кал. темп.", "温度校准", "Kal. tepl." };
      return s[l];
    }
    case TextId::STOCK_SYNC: {
      static const char* const s[] = { "Stock Sync", "Sincr.", "Синхр.", "同步设定", "Synchr." };
      return s[l];
    }
    case TextId::HISTORY: {
      static const char* const s[] = { "History", "Historial", "История", "历史", "História" };
      return s[l];
    }
    case TextId::SETUP_WIFI: {
      static const char* const s[] = { "Setup WiFi", "WiFi", "Настройка WiFi", "WiFi 设置", "Nastaviť WiFi" };
      return s[l];
    }
    case TextId::WIFI: {
      static const char* const s[] = { "WiFi", "WiFi", "WiFi", "WiFi", "WiFi" };
      return s[l];
    }
    case TextId::SETTINGS: {
      static const char* const s[] = { "Settings", "Ajustes", "Настройки", "设置", "Nastavenia" };
      return s[l];
    }
    case TextId::THEME: {
      static const char* const s[] = { "Theme", "Tema", "Тема", "主题", "Téma" };
      return s[l];
    }
    case TextId::BRIGHTNESS: {
      static const char* const s[] = { "Brightness", "Brillo", "Яркость", "亮度", "Jas" };
      return s[l];
    }
    case TextId::FOOTER_HINTS: {
      static const char* const s[] = { "Footer Hints", "Ayuda", "Подсказки", "底部提示", "Pomocník" };
      return s[l];
    }
    case TextId::LANGUAGE: {
      static const char* const s[] = { "Language", "Idioma", "Язык", "语言", "Jazyk" };
      return s[l];
    }
    case TextId::POST_RUN_FAN: {
      static const char* const s[] = { "Post-Run Fan", "Vent. final", "Вент. после", "回流后风扇", "Vent. po" };
      return s[l];
    }
    case TextId::DEVICE_INFO: {
      static const char* const s[] = { "Device Info", "Información", "Об устройстве", "设备信息", "Info" };
      return s[l];
    }
    case TextId::UPDATE_FIRMWARE: {
      static const char* const s[] = { "Update Firmware", "Firmware", "Прошивка", "固件更新", "Firmvér" };
      return s[l];
    }
    case TextId::FIRMWARE: {
      static const char* const s[] = { "Firmware", "Firmware", "Прошивка", "固件", "Firmvér" };
      return s[l];
    }
    case TextId::INIT_STORAGE: {
      static const char* const s[] = { "Init Storage", "Formatear", "Формат FS", "初始化存储", "Formát FS" };
      return s[l];
    }
    case TextId::RESET_CALIBRATION: {
      static const char* const s[] = { "Reset Calib", "Reiniciar cal.", "Сброс калибр.", "重置校准", "Reset kalib." };
      return s[l];
    }
    case TextId::PLATE_TEMP: {
      static const char* const s[] = { "PLATE TEMP", "PLACA", "НАГРЕВ", "板温", "TEPLOTA" };
      return s[l];
    }
    case TextId::SENSOR_FAULT: {
      static const char* const s[] = { "! FAULT", "! FALLO", "! ОШИБКА", "! 故障", "! CHYBA" };
      return s[l];
    }
    case TextId::SENSOR_OK: {
      static const char* const s[] = { "SENSOR OK", "SENSOR OK", "ДАТЧИК OK", "传感器正常", "SNÍMAČ OK" };
      return s[l];
    }
    case TextId::RATE: {
      static const char* const s[] = { "RATE C/s", "RITMO C/s", "СКОР. C/s", "速率 C/s", "RÝCHL. C/s" };
      return s[l];
    }
    case TextId::FAN: {
      static const char* const s[] = { "FAN", "VENT.", "ВЕНТ.", "风扇", "VENT." };
      return s[l];
    }
    case TextId::ON: {
      static const char* const s[] = { "ON", "SI", "ВКЛ", "开", "ZAP" };
      return s[l];
    }
    case TextId::OFF: {
      static const char* const s[] = { "OFF", "NO", "ВЫКЛ", "关", "VYP" };
      return s[l];
    }
    case TextId::ONLINE: {
      static const char* const s[] = { "ONLINE", "EN LÍNEA", "В СЕТИ", "在线", "ONLINE" };
      return s[l];
    }
    case TextId::OFFLINE: {
      static const char* const s[] = { "OFFLINE", "OFFLINE", "НЕТ СЕТИ", "离线", "OFFLINE" };
      return s[l];
    }
    case TextId::CONNECTED: {
      static const char* const s[] = { "CONNECTED", "CONECTADO", "ПОДКЛЮЧЕНО", "已连接", "PRIPOJENÉ" };
      return s[l];
    }
    case TextId::SETUP: {
      static const char* const s[] = { "SETUP", "CONFIG.", "НАСТР.", "设置中", "NASTAV." };
      return s[l];
    }
    case TextId::SETUP_ACTIVE: {
      static const char* const s[] = { "SETUP ACTIVE", "CONFIG. ACT.", "АКТИВНО", "设置已开启", "AKTÍVNE" };
      return s[l];
    }
    case TextId::STABLE: {
      static const char* const s[] = { "STABLE", "ESTABLE", "СТАБИЛЬНО", "稳定", "STABILNÉ" };
      return s[l];
    }
    case TextId::WAIT: {
      static const char* const s[] = { "WAIT", "ESPERE", "ЖДИТЕ", "等待", "ČAKAJTE" };
      return s[l];
    }
    case TextId::SENDING: {
      static const char* const s[] = { "SENDING", "ENVIANDO", "ОТПРАВКА", "发送中", "ODOSIELA" };
      return s[l];
    }
    case TextId::SYNCHRONIZED: {
      static const char* const s[] = { "SYNCED", "SINCR.", "СИНХР.", "已同步", "SYNCHR." };
      return s[l];
    }
    case TextId::COMPLETE: {
      static const char* const s[] = { "COMPLETE", "LISTO", "ГОТОВО", "完成", "HOTOVO" };
      return s[l];
    }
    case TextId::STOPPED: {
      static const char* const s[] = { "STOPPED", "DETENIDO", "СТОП", "已停止", "ZASTAVENÉ" };
      return s[l];
    }
    case TextId::FAULT: {
      static const char* const s[] = { "FAULT", "FALLO", "ОШИБКА", "故障", "CHYBA" };
      return s[l];
    }
    case TextId::LOGGING: {
      static const char* const s[] = { "LOGGING", "GRABANDO", "ЗАПИСЬ", "记录中", "ZÁZNAM" };
      return s[l];
    }
    case TextId::NO_LOG: {
      static const char* const s[] = { "NO LOG", "SIN LOG", "БЕЗ ЛОГА", "无记录", "BEZ LOGU" };
      return s[l];
    }
    case TextId::TRACK_ONLY: {
      static const char* const s[] = { "TRACK ONLY", "SOLO SEG.", "МОНИТОРИНГ", "仅监控", "MONITOR" };
      return s[l];
    }
    case TextId::SIM_MODE: {
      static const char* const s[] = { "SIMULATION", "SIMULACIÓN", "СИМУЛЯЦИЯ", "模拟", "SIMULÁCIA" };
      return s[l];
    }
    case TextId::SESSION_LOGS: {
      static const char* const s[] = { "SESSION LOGS", "SESIONES", "ЖУРНАЛ", "历史记录", "ZÁZNAMY" };
      return s[l];
    }
    case TextId::SYSTEM_INFO: {
      static const char* const s[] = { "SYSTEM INFO", "INFO", "ИНФО", "系统信息", "INFO" };
      return s[l];
    }
    case TextId::USB_UPDATE: {
      static const char* const s[] = { "USB UPDATE", "USB", "USB", "USB 更新", "USB" };
      return s[l];
    }
    case TextId::HINT_NAV: {
      static const char* const s[] = { "UP/DN", "ARR/ABJ", "ВВ/ВН", "上下", "H/D" };
      return s[l];
    }
    case TextId::HINT_SELECT: {
      static const char* const s[] = { "OK SELECT", "OK ELEGIR", "OK ВЫБОР", "OK 选择", "OK VYBRAŤ" };
      return s[l];
    }
    case TextId::HINT_CYCLE: {
      static const char* const s[] = { "OK CYCLE", "OK CAMB.", "OK СМЕНА", "OK 切换", "OK ZMENIŤ" };
      return s[l];
    }
    case TextId::HINT_BACK: {
      static const char* const s[] = { "BACK", "ATRÁS", "НАЗАД", "返回", "SPÄŤ" };
      return s[l];
    }
    case TextId::HINT_BACK_STOP: {
      static const char* const s[] = { "BACK STOP", "ATRÁS PARAR", "НАЗ. СТОП", "返回 停止", "SPÄŤ STOP" };
      return s[l];
    }
    case TextId::HINT_BACK_CANCEL: {
      static const char* const s[] = { "BACK CANCEL", "ATRÁS CANC.", "НАЗ. ОТМ.", "返回 取消", "SPÄŤ ZRUŠ." };
      return s[l];
    }
    case TextId::HINT_BACK_PROFILES: {
      static const char* const s[] = { "BACK LIST", "ATRÁS LISTA", "НАЗ. СПИС.", "返回 列表", "SPÄŤ ZOZN." };
      return s[l];
    }
    case TextId::HINT_UPDN_PROFILE: {
      static const char* const s[] = { "UP/DN PROF", "ARR/ABJ PERF", "ВВ/ВН ПРОФ.", "上下 曲线", "H/D PROFIL" };
      return s[l];
    }
    case TextId::HINT_UPDN_TEMP: {
      static const char* const s[] = { "UP/DN TEMP", "ARR/ABJ TEMP", "ВВ/ВН ТЕМП.", "上下 温度", "H/D TEPL." };
      return s[l];
    }
    case TextId::HINT_UPDN_TIME: {
      static const char* const s[] = { "UP/DN TIME", "ARR/ABJ TIEM", "ВВ/ВН ВРЕМЯ", "上下 时间", "H/D ČAS" };
      return s[l];
    }
    case TextId::HINT_UPDN_ADJ: {
      static const char* const s[] = { "UP/DN ADJ", "ARR/ABJ AJUS", "ВВ/ВН КОРР.", "上下 调整", "H/D UPRAV." };
      return s[l];
    }
    case TextId::HINT_UP_ON: {
      static const char* const s[] = { "UP ON", "ARR SI", "ВВ ВКЛ", "上 开", "HORE ZAP" };
      return s[l];
    }
    case TextId::HINT_DOWN_OFF: {
      static const char* const s[] = { "DOWN OFF", "ABJ NO", "ВН ВЫКЛ", "下 关", "DOLE VYP" };
      return s[l];
    }
    case TextId::HINT_UP_CONNECT: {
      static const char* const s[] = { "UP CONN", "ARR CONECT.", "ВВ ПОДКЛ.", "上 连接", "HORE PRIP." };
      return s[l];
    }
    case TextId::HINT_OK_START: {
      static const char* const s[] = { "OK START", "OK INICIAR", "OK СТАРТ", "OK 开始", "OK ŠTART" };
      return s[l];
    }
    case TextId::HINT_OK_SIMULATE: {
      static const char* const s[] = { "OK SIM", "OK SIMULAR", "OK СИМ.", "OK 模拟", "OK SIM." };
      return s[l];
    }
    case TextId::HINT_OK_ADJUST: {
      static const char* const s[] = { "OK ADJ", "OK AJUST.", "OK КОРР.", "OK 调整", "OK UPRAV." };
      return s[l];
    }
    case TextId::HINT_OK_SEND: {
      static const char* const s[] = { "OK SEND", "OK ENVIAR", "OK ОТПР.", "OK 发送", "OK POSLAŤ" };
      return s[l];
    }
    case TextId::HINT_OK_SAVE: {
      static const char* const s[] = { "OK SAVE", "OK GUARD.", "OK СОХР.", "OK 保存", "OK ULOŽ." };
      return s[l];
    }
    case TextId::HINT_OK_RESET: {
      static const char* const s[] = { "OK RESET", "OK REINI.", "OK СБРОС", "OK 重置", "OK RESET" };
      return s[l];
    }
    case TextId::HINT_OK_ERASE: {
      static const char* const s[] = { "OK ERASE", "OK BORRAR", "OK СТЕР.", "OK 清除", "OK ZMAŽ" };
      return s[l];
    }
    case TextId::HINT_OK_VERIFY: {
      static const char* const s[] = { "OK VERIFY", "OK VERIF.", "OK ПОДТ.", "OK 确认", "OK OVERIŤ" };
      return s[l];
    }
    case TextId::HINT_OK_PREVIEW: {
      static const char* const s[] = { "OK PREVIEW", "OK VER", "OK ОБЗОР", "OK 预览", "OK NÁHĽ." };
      return s[l];
    }
    case TextId::HINT_OK_SETUP: {
      static const char* const s[] = { "OK SETUP", "OK CONFIG.", "OK НАСТР.", "OK 设置", "OK NASTAV." };
      return s[l];
    }
  }

  return "";
}
