import React, {
  useEffect,
  useState
} from "react";

import { createRoot } from "react-dom/client";

const stageNames = [
  "START",
  "RAMP",
  "SOAK",
  "REFLOW START",
  "REFLOW END",
  "COOL",
  "STOP"
];

const navigation = [
  ["Dashboard", "dashboard"],
  ["Live Monitor", "monitor"],
  ["Reflow", "reflow"],
  ["Bake", "bake"],
  ["Device Test", "test"],
  ["Sessions", "sessions"],
  ["Diagnostics", "diagnostics"],
  ["Firmware", "firmware"]
];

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
  const h = Math.floor(seconds / 3600);
  const m = Math.floor(seconds / 60) % 60;
  const s = Math.floor(seconds) % 60;

  const pad = n => String(n).padStart(2, "0");

  return h
    ? `${pad(h)}:${pad(m)}:${pad(s)}`
    : `${pad(m)}:${pad(s)}`;
}

function temperature(value) {
  return Number.isFinite(value)
    ? `${value.toFixed(1)} °C`
    : "—";
}

function Card({ label, value, color = "" }) {
  return (
    <div className="card">
      <div className="metric-label">
        {label}
      </div>

      <div className={`metric-value ${color}`}>
        {value}
      </div>
    </div>
  );
}

function Graph({
  points = [],
  actual = [],
  liquidus = 0,
  stepped = false
}) {
  const width = 900;
  const height = 305;

  const left = 55;
  const top = 18;
  const right = 20;
  const bottom = 38;

  const plotWidth = width - left - right;
  const plotHeight = height - top - bottom;

  const all = [...points, ...actual].filter(
    p =>
      Number.isFinite(p[0]) &&
      Number.isFinite(p[1])
  );

  const maxTime = Math.max(
    1,
    ...all.map(p => p[0])
  );

  const maxTemp = Math.max(
    100,
    Math.ceil(
      (Math.max(0, ...all.map(p => p[1])) + 20) / 50
    ) * 50
  );

  const x = t => left + t / maxTime * plotWidth;

  const y = v =>
    top + plotHeight - v / maxTemp * plotHeight;

  function path(data, step = false) {
    if (!data.length) return "";

    let output = `M ${x(data[0][0])} ${y(data[0][1])}`;

    for (let i = 1; i < data.length; i++) {
      const [t, v] = data[i];

      if (step) {
        output += ` H ${x(t)} V ${y(v)}`;
      } else {
        output += ` L ${x(t)} ${y(v)}`;
      }
    }

    return output;
  }

  return (
    <>
      <div className="legend">
        {points.length > 0 && (
          <span style={{ color: "var(--purple)" }}>
            Target
          </span>
        )}

        {actual.length > 0 && (
          <span style={{ color: "var(--green)" }}>
            Actual
          </span>
        )}

        {liquidus > 0 && (
          <span style={{ color: "var(--warning)" }}>
            Liquidus {liquidus}°C
          </span>
        )}
      </div>

      <svg
        viewBox={`0 0 ${width} ${height}`}
        className="graph"
      >
        {liquidus > 0 && liquidus < maxTemp && (
          <rect
            x={left}
            y={top}
            width={plotWidth}
            height={Math.max(0, y(liquidus) - top)}
            fill="#231a16"
          />
        )}

        {Array.from({
          length: maxTemp / 50 + 1
        }, (_, i) => {
          const value = i * 50;

          return (
            <g key={i}>
              <line
                x1={left}
                y1={y(value)}
                x2={width - right}
                y2={y(value)}
                stroke="#29332e"
              />

              <text
                x={left - 10}
                y={y(value) + 4}
                textAnchor="end"
                fontSize="12"
                fill="#93a49b"
              >
                {value}
              </text>
            </g>
          );
        })}

        {Array.from({ length: 7 }, (_, i) => {
          const time = maxTime * i / 6;

          return (
            <g key={i}>
              <line
                x1={x(time)}
                x2={x(time)}
                y1={top}
                y2={height - bottom}
                stroke="#202c25"
              />

              <text
                x={x(time)}
                y={height - 15}
                textAnchor={
                  i === 6 ? "end" :
                  i === 0 ? "start" : "middle"
                }
                fontSize="12"
                fill="#93a49b"
              >
                {formatDuration(time)}
              </text>
            </g>
          );
        })}

        {liquidus > 0 && liquidus < maxTemp && (
          <line
            x1={left}
            x2={width - right}
            y1={y(liquidus)}
            y2={y(liquidus)}
            stroke="#ffaf52"
            strokeDasharray="5 5"
          />
        )}

        <path
          d={path(points, stepped)}
          fill="none"
          stroke="#b49afa"
          strokeWidth="2.5"
          strokeLinejoin="round"
        />

        <path
          d={path(actual)}
          fill="none"
          stroke="#55e69b"
          strokeWidth="2.5"
          strokeLinejoin="round"
        />

        {points.map(([t,v],i) => (
          <circle
            key={i}
            cx={x(t)}
            cy={y(v)}
            r="4"
            fill="#b49afa"
            stroke="#101714"
            strokeWidth="1.5"
          >
            <title>
              {`${formatDuration(t)} — ${v}°C`}
            </title>
          </circle>
        ))}
      </svg>
    </>
  );
}

function Dashboard({ status, history }) {
  return (
    <>
      <div className="cards">
        <Card
          label="PLATE TEMPERATURE"
          value={temperature(status.temperature)}
          color="green"
        />

        <Card
          label="ESTIMATED SETPOINT"
          value={
            status.setpoint !== undefined
              ? `${status.setpoint} °C`
              : "—"
          }
        />

        <Card
          label="COOLING OUTPUT"
          value={
            status.fan1 !== undefined
              ? `${status.fan1}%`
              : "—"
          }
          color="blue"
        />

        <Card
          label="SESSION"
          value={status.state || "—"}
        />
      </div>

      <section className="panel">
        <h2>Temperature history</h2>

        <Graph actual={history} />
      </section>

      <div className="cards">
        <Card
          label="TEMPERATURE RATE"
          value={
            Number.isFinite(status.rate)
              ? `${status.rate.toFixed(2)} °C/s`
              : "—"
          }
        />

        <Card
          label="TARGET"
          value={temperature(status.target)}
          color="purple"
        />

        <Card
          label="ELAPSED"
          value={
            formatDuration(
              (status.elapsedMs || 0) / 1000
            )
          }
        />

        <Card
          label="TIME ABOVE LIQUIDUS"
          value={
            formatDuration(
              (status.talMs || 0) / 1000
            )
          }
        />
      </div>

      <p className="notice">
        Heating is initiated locally on the device,
        not from the browser.
      </p>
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
        [0,25,0,0],
        [30,100,0,0],
        [120,150,0,0],
        [200,235,0,0],
        [210,235,0,0],
        [240,183,0,0],
        [300,40,0,0]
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
        [0,60,0,0],
        [3600,60,0,0]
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
      [0,40,0,0],
      [120,60,0,0],
      [240,60,0,0]
    ]
  };
}

function ProfileEditor({ mode }) {
  const [profiles, setProfiles] = useState([]);

  const [profile, setProfile] = useState(
    newProfile(mode)
  );

  const [simple, setSimple] = useState(
    mode === 0
  );

  const [message, setMessage] = useState("");
  const [error, setError] = useState(false);

  const [scale, setScale] = useState(100);

  async function load() {
    const data = await request("/api/profiles");

    setProfiles(
      data.filter(p => p.mode === mode)
    );
  }

  useEffect(() => {
    setProfile(newProfile(mode));
    setSimple(mode === 0);

    load().catch(e => {
      setMessage(e.message);
      setError(true);
    });
  }, [mode]);

  function update(field, value) {
    setProfile(p => ({
      ...p,
      [field]: value
    }));
  }

  function changePoint(index, field, value) {
    const number = Number(value);

    setProfile(p => {
      const points = p.points.map(
        row => [...row]
      );

      points[index][field] = number;

      if (
        simple &&
        mode === 0 &&
        field === 1 &&
        points.length === 7 &&
        (index === 3 || index === 4)
      ) {
        points[3][1] = number;
        points[4][1] = number;
      }

      const result = {
        ...p,
        points
      };

      if (
        simple &&
        mode === 0 &&
        points.length === 7
      ) {
        result.preheatEnd = points[1][0];
        result.soakEnd = points[2][0];
        result.reflowEnd = points[5][0];
      }

      return result;
    });
  }

  function selectProfile(id) {
    const selected = profiles.find(
      p => p.id === Number(id)
    );

    if (!selected) return;

    setProfile(
      JSON.parse(JSON.stringify(selected))
    );

    setSimple(
      mode === 0 &&
      selected.points.length === 7 &&
      selected.points[3][1] === selected.points[4][1]
    );

    setScale(100);
    setMessage("");
  }

  function duplicate() {
    setProfile(p => ({
      ...p,
      id: -1,
      factory: false,
      name: p.name.slice(0, 25) + " copy"
    }));

    setMessage("Editing a new copy.");
    setError(false);
  }

  function validate(p) {
    if (!p.name.trim()) {
      return "Enter a profile name.";
    }

    if (
      p.points.length < 2 ||
      p.points.length > 24
    ) {
      return "Use between 2 and 24 points.";
    }

    if (p.points[0][0] !== 0) {
      return "The first point must start at zero seconds.";
    }

    for (let i = 0; i < p.points.length; i++) {
      const [t,v,f1,f2] = p.points[i];

      if (
        !Number.isInteger(t) ||
        t < 0 ||
        t > 172800
      ) {
        return "Invalid time.";
      }

      if (i && t <= p.points[i - 1][0]) {
        return "Times must increase from left to right.";
      }

      if (!Number.isFinite(v) || v < 0 || v > 400) {
        return "Temperature must be between 0 and 400°C.";
      }

      if (
        f1 < 0 || f1 > 100 ||
        f2 < 0 || f2 > 100
      ) {
        return "Fan output must be 0–100%.";
      }
    }

    if (mode === 0) {
      if (
        !(p.preheatEnd > 0 &&
          p.preheatEnd < p.soakEnd &&
          p.soakEnd < p.reflowEnd &&
          p.reflowEnd < p.points.at(-1)[0])
      ) {
        return "Check reflow stage boundaries.";
      }
    }

    return "";
  }

  async function save() {
    try {
      const problem = validate(profile);

      if (problem) {
        throw new Error(problem);
      }

      const result = await request("/api/profiles", {
        method: "POST",

        headers: {
          "Content-Type": "application/json"
        },

        body: JSON.stringify(profile)
      });

      setProfile(p => ({
        ...p,
        id: result.id,
        factory: false
      }));

      setMessage("Saved to Lyrion flash storage.");
      setError(false);

      await load();
    } catch (e) {
      setMessage(e.message);
      setError(true);
    }
  }

  async function remove() {
    if (
      !window.confirm("Delete this custom profile?")
    ) {
      return;
    }

    try {
      await request(
        `/api/profiles?id=${profile.id}`,
        { method: "DELETE" }
      );

      setProfile(newProfile(mode));

      setMessage("Profile removed.");
      setError(false);

      await load();
    } catch (e) {
      setMessage(e.message);
      setError(true);
    }
  }

  function applyScale() {
    const multiplier = Number(scale) / 100;

    if (
      !Number.isFinite(multiplier) ||
      multiplier < 0.25 ||
      multiplier > 4
    ) {
      setMessage("Time scaling must be 25–400%.");
      setError(true);
      return;
    }

    setProfile(p => ({
      ...p,

      points: p.points.map(([t,v,f1,f2]) => [
        Math.round(t * multiplier),
        v,
        f1,
        f2
      ]),

      preheatEnd: Math.round(
        (p.preheatEnd || 0) * multiplier
      ),

      soakEnd: Math.round(
        (p.soakEnd || 0) * multiplier
      ),

      reflowEnd: Math.round(
        (p.reflowEnd || 0) * multiplier
      )
    }));

    setScale(100);
  }

  function exportProfile() {
    const blob = new Blob(
      [JSON.stringify(profile, null, 2)],
      { type: "application/json" }
    );

    const url = URL.createObjectURL(blob);

    const link = document.createElement("a");

    link.href = url;
    link.download = "lyrion-profile.json";
    link.click();

    URL.revokeObjectURL(url);
  }

  async function importProfile(event) {
    try {
      const file = event.target.files[0];

      if (!file) return;

      if (file.size > 8192) {
        throw new Error("Profile exceeds 8 KB.");
      }

      const p = JSON.parse(await file.text());

      if (
        p.mode !== mode ||
        !Array.isArray(p.points)
      ) {
        throw new Error("Incorrect profile type.");
      }

      p.id = -1;
      p.factory = false;

      const problem = validate(p);

      if (problem) throw new Error(problem);

      setProfile(p);
      setSimple(false);

      setMessage("Profile imported. Review before saving.");
      setError(false);
    } catch (e) {
      setMessage(e.message);
      setError(true);
    }
  }

  const peak = Math.max(
    ...profile.points.map(p => p[1])
  );

  const duration = profile.points.at(-1)[0];

  return (
    <>
      {message && (
        <div className={`message ${error ? "error" : ""}`}>
          {message}
        </div>
      )}

      <section className="panel">
        <div className="toolbar">
          <h2>Profile library</h2>

          <div className="actions">
            <button
              className="secondary"
              onClick={() => {
                setProfile(newProfile(mode));
                setSimple(mode === 0);
              }}
            >
              New
            </button>

            <button
              className="secondary"
              onClick={duplicate}
            >
              Duplicate
            </button>

            <button
              className="primary"
              disabled={profile.factory}
              onClick={save}
            >
              Save
            </button>
          </div>
        </div>

        <select
          value={profile.id ?? -1}
          onChange={e => selectProfile(e.target.value)}
        >
          <option value="-1">
            Unsaved custom profile
          </option>

          {profiles.map(p => (
            <option value={p.id} key={p.id}>
              {p.name}
              {p.factory ? " · Factory" : ""}
            </option>
          ))}
        </select>

        {profile.factory && (
          <p className="notice">
            Factory profile. Duplicate it to save modifications.
          </p>
        )}
      </section>

      <section className="panel">
        <div className="toolbar">
          <h2>Profile editor</h2>

          {mode === 0 && (
            <button
              className="secondary"
              disabled={
                !simple &&
                profile.points.length !== 7
              }
              onClick={() => setSimple(!simple)}
            >
              {simple ? "Advanced" : "Simple"}
            </button>
          )}
        </div>

        <div className="fields">
          <label>
            Profile name

            <input
              maxLength={32}
              value={profile.name}
              onChange={e => update("name", e.target.value)}
            />
          </label>

          {mode === 0 && (
            <>
              <label>
                Alloy

                <input
                  maxLength={32}
                  value={profile.alloy}
                  onChange={e => update("alloy", e.target.value)}
                />
              </label>

              <label>
                Liquidus °C

                <input
                  type="number"
                  value={profile.liquidus}
                  onChange={e =>
                    update("liquidus", Number(e.target.value))
                  }
                />
              </label>
            </>
          )}
        </div>

        {mode === 0 && simple &&
         profile.points.length === 7 ? (
          <div className="table-scroll">
            <table className="profile-grid">
              <thead>
                <tr>
                  <th>STAGE</th>

                  {stageNames.map(name => (
                    <th key={name}>{name}</th>
                  ))}
                </tr>
              </thead>

              <tbody>
                {[0,1].map(field => (
                  <tr key={field}>
                    <td>
                      {field === 0 ? "Time (s)" : "Temp °C"}
                    </td>

                    {profile.points.map((point,i) => (
                      <td key={i}>
                        <input
                          type="number"
                          value={point[field]}

                          disabled={
                            field === 0 && i === 0
                          }

                          onChange={e =>
                            changePoint(
                              i,
                              field,
                              e.target.value
                            )
                          }
                        />
                      </td>
                    ))}
                  </tr>
                ))}
              </tbody>
            </table>

            <p>
              Reflow start and end temperatures are linked.
            </p>
          </div>
        ) : (
          <>
            <div className="table-scroll">
              <table>
                <thead>
                  <tr>
                    <th>POINT</th>
                    <th>TIME (s)</th>
                    <th>TEMP °C</th>
                    <th>FAN 1 %</th>
                    <th>FAN 2 %</th>
                    <th></th>
                  </tr>
                </thead>

                <tbody>
                  {profile.points.map((point,i) => (
                    <tr key={i}>
                      <td>{i + 1}</td>

                      {[0,1,2,3].map(field => (
                        <td key={field}>
                          <input
                            type="number"
                            value={point[field] ?? 0}

                            disabled={
                              field === 0 && i === 0
                            }

                            onChange={e =>
                              changePoint(
                                i,
                                field,
                                e.target.value
                              )
                            }
                          />
                        </td>
                      ))}

                      <td>
                        <button
                          className="danger"
                          disabled={
                            i === 0 ||
                            profile.points.length <= 2
                          }

                          onClick={() => {
                            update(
                              "points",
                              profile.points.filter(
                                (_,index) => index !== i
                              )
                            );
                          }}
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
                const last = profile.points.at(-1);

                update("points", [
                  ...profile.points,
                  [last[0] + 60, last[1], 0, 0]
                ]);
              }}
            >
              + Add point
            </button>

            {mode === 0 && (
              <div
                className="fields"
                style={{ marginTop: 18 }}
              >
                {[
                  ["preheatEnd", "Preheat end (s)"],
                  ["soakEnd", "Soak end (s)"],
                  ["reflowEnd", "Reflow end (s)"]
                ].map(([field,label]) => (
                  <label key={field}>
                    {label}

                    <input
                      type="number"
                      value={profile[field]}
                      onChange={e =>
                        update(field, Number(e.target.value))
                      }
                    />
                  </label>
                ))}
              </div>
            )}
          </>
        )}

        <div
          className="actions"
          style={{ marginTop: 20 }}
        >
          <input
            style={{ width: 100 }}
            type="number"
            min="25"
            max="400"
            value={scale}
            onChange={e => setScale(e.target.value)}
          />

          <button
            className="secondary"
            onClick={applyScale}
          >
            Apply time scale %
          </button>
        </div>
      </section>

      <section className="panel">
        <h2>Profile preview</h2>

        <Graph
          points={profile.points}
          liquidus={profile.liquidus || 0}
          stepped={mode !== 0}
        />
      </section>

      <div className="cards">
        <Card
          label="PEAK"
          value={`${peak} °C`}
          color="purple"
        />

        <Card
          label="DURATION"
          value={formatDuration(duration)}
        />

        <Card
          label="POINTS"
          value={profile.points.length}
        />
      </div>

      <section className="panel">
        <div className="actions">
          <button
            className="secondary"
            onClick={exportProfile}
          >
            Export JSON
          </button>

          <label>
            Import JSON

            <input
              type="file"
              accept=".json"
              onChange={importProfile}
            />
          </label>

          <button
            className="danger"
            disabled={
              profile.factory ||
              profile.id === -1
            }
            onClick={remove}
          >
            Delete profile
          </button>
        </div>

        <p className="notice">
          Fan values are stored as profile metadata.
          This development firmware does not automatically
          operate heating or fan outputs from a profile.
        </p>
      </section>
    </>
  );
}

function Sessions() {
  const [logs,setLogs] = useState([]);
  const [error,setError] = useState("");

  useEffect(() => {
    request("/api/logs")
      .then(setLogs)
      .catch(e => setError(e.message));
  }, []);

  return (
    <section className="panel">
      <h2>Recorded sessions</h2>

      {error && <p>{error}</p>}

      {!logs.length && (
        <p>No stored sessions.</p>
      )}

      <table>
        <thead>
          <tr>
            <th>SESSION</th>
            <th>FORMAT</th>
            <th>DOWNLOAD</th>
          </tr>
        </thead>

        <tbody>
          {logs.map(id => (
            <tr key={id}>
              <td>Session #{id}</td>
              <td>CSV telemetry</td>

              <td>
                <a href={`/api/log?id=${id}`}>
                  Download
                </a>
              </td>
            </tr>
          ))}
        </tbody>
      </table>
    </section>
  );
}

function Diagnostics({ status }) {
  const data = [
    ["Firmware", status.version],
    ["Raw temperature", temperature(status.raw)],
    ["Filtered temperature", temperature(status.filtered)],
    ["Calibrated temperature", temperature(status.temperature)],
    ["Sensor valid", status.sensorValid ? "Yes" : "No"],
    ["Mode", status.mode],
    ["State", status.state],
    ["Simulated", status.simulated ? "Yes" : "No"],
    ["Fan 1 output", `${status.fan1 ?? 0}%`],
    ["Filesystem", status.storage ? "Mounted" : "Unavailable"],
    [
      "Free storage",
      `${((status.freeBytes || 0) / 1024).toFixed(0)} KB`
    ]
  ];

  return (
    <section className="panel">
      <h2>Device diagnostics</h2>

      <table>
        <tbody>
          {data.map(([name,value]) => (
            <tr key={name}>
              <td className="muted">{name}</td>
              <td>{value || "—"}</td>
            </tr>
          ))}
        </tbody>
      </table>
    </section>
  );
}

function Firmware({ status }) {
  const [file, setFile] = useState(null);
  const [progress, setProgress] = useState(0);
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState("");
  const [error, setError] = useState(false);

  function upload() {
    if (!file) return;

    if (
      !window.confirm(
        "Install this firmware? The device will restart."
      )
    ) {
      return;
    }

    const form = new FormData();

    form.append("firmware", file, file.name);

    const xhr = new XMLHttpRequest();

    xhr.open("POST", "/api/update");

    xhr.upload.onprogress = e => {
      if (e.lengthComputable) {
        setProgress(Math.round(e.loaded / e.total * 100));
      }
    };

    xhr.onload = () => {
      setBusy(false);

      if (xhr.status === 200) {
        setProgress(100);
        setError(false);
        setMessage(
          "Firmware installed. The device is restarting; " +
          "reload this page in about 20 seconds."
        );
      } else {
        setError(true);
        setMessage(xhr.responseText || "Update failed.");
      }
    };

    xhr.onerror = () => {
      setBusy(false);
      setError(true);
      setMessage("Connection lost during upload.");
    };

    setBusy(true);
    setProgress(0);
    setError(false);
    setMessage("Uploading...");

    xhr.send(form);
  }

  return (
    <section className="panel">
      <h2>Firmware update</h2>

      <p>
        Installed firmware:
        {" "}
        <span className="code">
          {status.version}
        </span>
      </p>

      <p>
        In the Arduino IDE choose Sketch → Export Compiled
        Binary, then select the file named
        {" "}
        <span className="code">main.ino.bin</span>
        {" "}
        (not the one with “bootloader” or “merged” in the name).
      </p>

      {message && (
        <div className={`message ${error ? "error" : ""}`}>
          {message}
        </div>
      )}

      <div className="actions">
        <input
          type="file"
          accept=".bin"
          disabled={busy}
          onChange={e => setFile(e.target.files[0] || null)}
        />

        <button
          className="primary"
          disabled={!file || busy}
          onClick={upload}
        >
          {busy ? `Uploading ${progress}%` : "Install firmware"}
        </button>
      </div>

      {busy && (
        <div className="progress">
          <div style={{ width: `${progress}%` }} />
        </div>
      )}

      <p className="notice">
        Stop any running session first. Do not power off the
        device during the update. Only use this on a network
        you trust.
      </p>
    </section>
  );
}
function App() {
  const [page,setPage] = useState("dashboard");

  const [status,setStatus] = useState({});

  const [connected,setConnected] = useState(false);

  const [history,setHistory] = useState([]);

  useEffect(() => {
    let alive = true;
    let timer;

    async function poll() {
      try {
        const data = await request("/api/status");

        if (!alive) return;

        setStatus(data);
        setConnected(true);

        if (Number.isFinite(data.temperature)) {
          setHistory(previous => {
            const next = [
              ...previous,
              [Date.now() / 1000, data.temperature]
            ].slice(-600);

            return next;
          });
        }
      } catch {
        if (alive) setConnected(false);
      }

      if (alive) {
        timer = setTimeout(poll,1000);
      }
    }

    poll();

    return () => {
      alive = false;
      clearTimeout(timer);
    };
  }, []);

  const normalizedHistory = history.map(
    ([time,temp]) => [
      time - history[0][0],
      temp
    ]
  );

  const title = navigation.find(
    item => item[1] === page
  )?.[0];

  return (
    <div className="layout">

      <aside className="sidebar">
        <div className="brand">LYRION</div>

        <div className="subtitle">
          THERMAL INSTRUMENT
        </div>

        <nav className="navigation">
          {navigation.map(([label,id],i) => (
            <React.Fragment key={id}>
              {i === 0 && (
                <div className="nav-title">
                  OVERVIEW
                </div>
              )}

              {i === 2 && (
                <div className="nav-title">
                  PROFILES
                </div>
              )}

              {i === 5 && (
                <div className="nav-title">
                  SYSTEM
                </div>
              )}

              <button
                className={
                  "nav-item " +
                  (page === id ? "active" : "")
                }

                onClick={() => setPage(id)}
              >
                {label}
              </button>
            </React.Fragment>
          ))}
        </nav>
      </aside>

      <main className="content">
        <header className="top">
          <h1>{title}</h1>

          <span
            className={
              "status " +
              (connected ? "connected" : "disconnected")
            }
          >
            ● {connected ? "Connected" : "Disconnected"}
          </span>
        </header>

        {page === "dashboard" && (
          <Dashboard
            status={status}
            history={normalizedHistory}
          />
        )}

        {page === "monitor" && (
          <>
            <div className="cards">
              <Card
                label="ACTUAL"
                value={temperature(status.temperature)}
                color="green"
              />

              <Card
                label="TARGET"
                value={temperature(status.target)}
                color="purple"
              />

              <Card
                label="MODE"
                value={status.mode || "—"}
              />
            </div>

            <section className="panel">
              <h2>Live plate temperature</h2>

              <Graph actual={normalizedHistory} />
            </section>
          </>
        )}

        {page === "reflow" && (
          <ProfileEditor key="reflow" mode={0} />
        )}

        {page === "bake" && (
          <ProfileEditor key="bake" mode={1} />
        )}

        {page === "test" && (
          <ProfileEditor key="test" mode={2} />
        )}

        {page === "sessions" && (
          <Sessions />
        )}

        {page === "diagnostics" && (
          <Diagnostics status={status} />
        )}

        {page === "firmware" && (
          <Firmware status={status} />
        )}
      </main>
    </div>
  );
}

createRoot(
  document.getElementById("root")
).render(<App />);