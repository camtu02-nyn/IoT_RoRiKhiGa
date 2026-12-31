// ====== 1. Firebase Config ======
const firebaseConfig = {
  apiKey: "AIzaSyB0oad1kNuoQhIbtRjpaehXNCnoZ59x_AQ",
  authDomain: "btnhom-644a9.firebaseapp.com",
  databaseURL:
    "https://btnhom-644a9-default-rtdb.asia-southeast1.firebasedatabase.app",
  projectId: "btnhom-644a9",
  storageBucket: "btnhom-644a9.firebasestorage.app",
  messagingSenderId: "564494978010",
  appId: "1:564494978010:web:ba1bab6d09d08868930ee3",
  measurementId: "G-P8DGGMSZFE",
};

firebase.initializeApp(firebaseConfig);
const database = firebase.database();

// ====== 2. Biến toàn cục ======
const MAX_POINTS = 25;
let chartTemp, chartHumi, chartGas, chartCombined;
let dataLabels = [],
  tempData = [],
  humiData = [],
  gasData = [];

const controlState = {
  ledXanh: { manual: false, state: false },
  ledDo: { manual: false, state: false },
  ledVang: { manual: false, state: false },
  buzzer: { manual: false, state: false },
};

// ====== 3. Khởi tạo biểu đồ ======
function initCharts() {
  const common = {
    responsive: true,
    animation: { duration: 400 },
    scales: { x: { grid: { display: false } }, y: { beginAtZero: true } },
  };

  chartTemp = new Chart(document.getElementById("chartTemp"), {
    type: "line",
    data: {
      labels: [],
      datasets: [
        {
          label: "Nhiệt độ (°C)",
          data: [],
          borderColor: "red",
          backgroundColor: "rgba(255,0,0,0.1)",
          tension: 0.3,
        },
      ],
    },
    options: common,
  });
  chartHumi = new Chart(document.getElementById("chartHumi"), {
    type: "line",
    data: {
      labels: [],
      datasets: [
        {
          label: "Độ ẩm (%)",
          data: [],
          borderColor: "blue",
          backgroundColor: "rgba(0,0,255,0.1)",
          tension: 0.3,
        },
      ],
    },
    options: common,
  });
  chartGas = new Chart(document.getElementById("chartGas"), {
    type: "line",
    data: {
      labels: [],
      datasets: [
        {
          label: "Gas (ppm)",
          data: [],
          borderColor: "orange",
          backgroundColor: "rgba(255,165,0,0.1)",
          tension: 0.3,
        },
      ],
    },
    options: common,
  });
  chartCombined = new Chart(document.getElementById("chartCombined"), {
    type: "line",
    data: {
      labels: [],
      datasets: [
        {
          label: "Nhiệt độ (°C)",
          data: [],
          borderColor: "red",
          backgroundColor: "rgba(255,0,0,0.05)",
          tension: 0.3,
          yAxisID: "y",
        },
        {
          label: "Độ ẩm (%)",
          data: [],
          borderColor: "blue",
          backgroundColor: "rgba(0,0,255,0.05)",
          tension: 0.3,
          yAxisID: "y1",
        },
        {
          label: "Gas (ppm)",
          data: [],
          borderColor: "orange",
          backgroundColor: "rgba(255,165,0,0.05)",
          tension: 0.3,
          yAxisID: "y2",
        },
      ],
    },
    options: {
      responsive: true,
      interaction: { mode: "index", intersect: false },
      stacked: false,
      scales: {
        y: {
          type: "linear",
          display: true,
          position: "left",
          title: { display: true, text: "Nhiệt độ / Độ ẩm" },
        },
        y1: {
          type: "linear",
          display: true,
          position: "right",
          grid: { drawOnChartArea: false },
          title: { display: true, text: "Độ ẩm (%)" },
        },
        y2: {
          type: "linear",
          display: true,
          position: "right",
          grid: { drawOnChartArea: false },
          title: { display: true, text: "Gas (ppm)" },
        },
      },
    },
  });
}

// ====== 4. Thêm điểm dữ liệu (kiểm tra an toàn) ======
function addDataPoint(label, t, h, g) {
  // Nếu dữ liệu không hợp lệ, gán 0
  t = t !== undefined && t !== null ? t : 0;
  h = h !== undefined && h !== null ? h : 0;
  g = g !== undefined && g !== null ? g : 0;

  dataLabels.push(label);
  tempData.push(t);
  humiData.push(h);
  gasData.push(g);

  while (dataLabels.length > MAX_POINTS) {
    dataLabels.shift();
    tempData.shift();
    humiData.shift();
    gasData.shift();
  }

  chartTemp.data.labels = dataLabels;
  chartTemp.data.datasets[0].data = tempData;
  chartTemp.update();

  chartHumi.data.labels = dataLabels;
  chartHumi.data.datasets[0].data = humiData;
  chartHumi.update();

  chartGas.data.labels = dataLabels;
  chartGas.data.datasets[0].data = gasData;
  chartGas.update();

  chartCombined.data.labels = dataLabels;
  chartCombined.data.datasets[0].data = tempData;
  chartCombined.data.datasets[1].data = humiData;
  chartCombined.data.datasets[2].data = gasData;
  chartCombined.update();

  document.getElementById("tempValue").textContent = t.toFixed(1) + "°C";
  document.getElementById("humiValue").textContent = h.toFixed(0) + "%";
  document.getElementById("gasValue").textContent = g + " ppm";

  const card = document.getElementById("alertCard");
  const txt = document.getElementById("alertText");
  if (t > 30 || g > 40) {
    card.classList.add("text-bg-danger");
    card.classList.remove("text-bg-light");
    txt.textContent = "⚠️ NGUY HIỂM";
    txt.classList.add("text-white");
  } else {
    card.classList.remove("text-bg-danger");
    card.classList.add("text-bg-light");
    txt.textContent = "✅ AN TOÀN";
    txt.classList.remove("text-white");
  }
}

// ====== 5. Lắng nghe Firebase với tên trường mới ======
function listenSensorData() {
  database
    .ref("sensorData")
    .limitToLast(MAX_POINTS)
    .on("child_added", (snap) => {
      const d = snap.val();
      // Sửa: dùng đúng tên field mới từ ESP32
      const nhietdo = d["nhietdo(C)"]; // trường mới
      const doam = d["doam(%)"]; // trường mới
      const khigas = d["khigas(ppm)"]; // trường mới
      const thoigian = d["thoigian"];

      if (
        nhietdo !== undefined &&
        doam !== undefined &&
        khigas !== undefined &&
        thoigian
      ) {
        const label = thoigian.substring(11, 19); // lấy HH:MM:SS
        addDataPoint(label, nhietdo, doam, khigas);
      } else {
        console.warn("Bỏ qua bản ghi không đủ dữ liệu:", d);
      }
    });
}

// ====== 6. Điều khiển ======
function listenControls() {
  database.ref("controls").on("value", (snap) => {
    const data = snap.val();
    if (!data) return;
    for (let dev in controlState) {
      if (data[dev]) {
        controlState[dev].manual = data[dev].manual;
        controlState[dev].state = data[dev].state;
      }
    }
    updateButtons();
  });
}

function updateButtons() {
  const map = {
    ledXanh: "btnLedXanh",
    ledDo: "btnLedDo",
    ledVang: "btnLedVang",
    buzzer: "btnBuzzer",
  };
  for (let dev in map) {
    const btn = document.getElementById(map[dev]);
    if (!btn) continue;
    const ctrl = controlState[dev];
    if (ctrl.manual) {
      btn.innerHTML = btn.innerHTML.replace(
        /<br><small>.*<\/small>/,
        "<br><small>Đã tắt thủ công</small>",
      );
      btn.classList.remove(
        "btn-outline-success",
        "btn-outline-danger",
        "btn-outline-warning",
        "btn-outline-dark",
      );
      btn.classList.add("btn-secondary");
    } else {
      btn.innerHTML = btn.innerHTML.replace(
        /<br><small>.*<\/small>/,
        "<br><small>Tự động</small>",
      );
      btn.classList.remove("btn-secondary");
      if (dev === "ledXanh") btn.classList.add("btn-outline-success");
      else if (dev === "ledDo") btn.classList.add("btn-outline-danger");
      else if (dev === "ledVang") btn.classList.add("btn-outline-warning");
      else btn.classList.add("btn-outline-dark");
    }
  }
}

async function toggleDevice(device) {
  const cur = controlState[device];
  const newManual = !cur.manual;
  const newState = false;
  try {
    const res = await fetch("/api/control", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ device, manual: newManual, state: newState }),
    });
    if (!res.ok) throw new Error("Lỗi mạng");
    controlState[device].manual = newManual;
    controlState[device].state = newState;
    updateButtons();
  } catch (e) {
    alert("Không gửi được lệnh: " + e.message);
  }
}

// ====== 7. Khởi động ======
window.onload = () => {
  initCharts();
  listenSensorData();
  listenControls();
};
