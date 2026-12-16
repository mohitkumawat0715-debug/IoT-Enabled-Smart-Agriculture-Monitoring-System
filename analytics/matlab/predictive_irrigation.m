% =========================================================================
% Smart Agriculture Predictive Irrigation - ThingSpeak MATLAB Analysis
% Runs natively inside ThingSpeak (no external toolboxes required)
% =========================================================================

% --- 1. CONFIGURATION (Set your ThingSpeak & OpenWeatherMap keys) ---
readChannelID  = 1234567;                  % Replace with your Channel ID
readAPIKey     = 'YOUR_READ_API_KEY';      % ThingSpeak Read API Key
writeAPIKey    = 'YOUR_WRITE_API_KEY';     % ThingSpeak Write API Key
owmApiKey      = 'YOUR_OWM_API_KEY';       % OpenWeatherMap Free API Key
cityQuery      = 'Kota,IN';                % Kota, Rajasthan
moistureThresh = 30.0;                     % Pump ON threshold (%)

% --- 2. READ LAST 24 HOURS OF SENSOR DATA ---
[data, timestamps] = thingSpeakRead(readChannelID, ...
    'Fields', [1, 2, 3, 6], ...
    'NumPoints', 200, ...
    'ReadKey', readAPIKey);

validIdx = ~isnan(data(:,1));
soil     = data(validIdx, 1);
temp     = data(validIdx, 2);
hum      = data(validIdx, 3);
ts       = timestamps(validIdx);

if numel(soil) < 2
    error('Insufficient data points to compute drying rate.');
end

moistureNow = soil(end);
tempNow     = temp(end);
humNow      = hum(end);

% Find reading closest to 6 hours ago
targetTime = ts(end) - hours(6);
[~, idx6h] = min(abs(ts - targetTime));
elapsedHrs = max(hours(ts(end) - ts(idx6h)), 0.5);
moisture6h = soil(idx6h);

% Positive drying rate (% moisture lost per hour)
soilDropRate = (moisture6h - moistureNow) / elapsedHrs;

% Fallback to overall 24h drying rate if pump ran in the last 6h (rate <= 0)
if soilDropRate <= 0.05
    totalHrs     = max(hours(ts(end) - ts(1)), 1.0);
    soilDropRate = max((max(soil) - moistureNow) / totalHrs, 0.5);
end

% --- 3. FETCH OPENWEATHERMAP 6-HOUR RAIN FORECAST FOR KOTA, RAJASTHAN ---
rainProbPct = 0;
try
    owmUrl  = sprintf('https://api.openweathermap.org/data/2.5/forecast?q=%s&cnt=2&units=metric&appid=%s', ...
                      cityQuery, owmApiKey);
    weather = webread(owmUrl);
    % Max probability of precipitation across next 2x3h = 6 hours
    pops = arrayfun(@(x) x.pop, weather.list);
    rainProbPct = max(pops) * 100;
catch ME
    fprintf('Weather API unavailable (%s). Proceeding with sensor-only prediction.\n', ME.message);
end

% --- 4. PREDICT NEXT IRRIGATION TIME WITH WEATHER ADJUSTMENTS ---
if moistureNow <= moistureThresh
    hoursLeft = 0;
else
    hoursLeft = (moistureNow - moistureThresh) / soilDropRate;

    % Heat adjustment: soil evaporates faster above 35C
    if tempNow > 35.0
        hoursLeft = hoursLeft * 0.8;
    end
    % Humidity adjustment: soil dries slower above 80% RH
    if humNow > 80.0
        hoursLeft = hoursLeft * 1.2;
    end
    % Rain forecast adjustment: > 70% rain in next 6h -> SKIP irrigation
    if rainProbPct > 70.0
        hoursLeft = hoursLeft + 12.0;
    end
end

% --- 5. GENERATE FARMER RECOMMENDATION (IST Timezone) ---
istNow      = datetime('now', 'TimeZone', 'Asia/Kolkata');
nextIrrTime = istNow + hours(hoursLeft);

if rainProbPct > 70.0
    recommendation = sprintf('SKIP Irrigation - Rain forecast (%.0f%%) in next 6h for Kota', rainProbPct);
elseif hoursLeft <= 0.1
    recommendation = 'URGENT: Soil below 30% - Start Pump NOW';
elseif hoursLeft < 1.0
    recommendation = sprintf('URGENT: Irrigate in %.0f min', hoursLeft * 60);
else
    recommendation = sprintf('Next Irrigation Needed in ~%.1f Hours at %s IST', ...
                             hoursLeft, datestr(nextIrrTime, 'hh:MM AM'));
end

fprintf('Current Soil: %.1f%% | Drop Rate: %.2f%%/hr | Temp: %.1fC | Hum: %.1f%% | Rain: %.0f%%\n', ...
        moistureNow, soilDropRate, tempNow, humNow, rainProbPct);
fprintf('Predicted hoursLeft: %.2f h | Advice: %s\n', hoursLeft, recommendation);

% --- 6. WRITE PREDICTED hoursLeft TO FIELD 8 (Triggers ThingSpeak React Alert) ---
thingSpeakWrite(readChannelID, round(hoursLeft, 2), ...
    'Fields', 8, 'WriteKey', writeAPIKey);
