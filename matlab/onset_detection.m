clear;
clc;
close all;

% Load audio file
[file, path] = uigetfile('*.mp3');

if isequal(file, 0)
    return;
end

[y, Fs] = audioread(fullfile(path, file));
y = mean(y, 2);

% Analysis parameters
windowSize = round(0.03 * Fs);
hopSize = round(0.01 * Fs);
NFFT = 2^nextpow2(windowSize);

window = 0.5 - 0.5*cos(2*pi*(0:windowSize-1)' ...
    /(windowSize-1));

numFrames = floor((length(y)-windowSize)/hopSize)+1;

flux = zeros(numFrames, 1);
previousSpectrum = zeros(NFFT/2+1, 1);

% Compute spectral flux
for k = 1:numFrames

    startIndex = (k-1)*hopSize + 1;

    frame = y(startIndex:startIndex+windowSize-1);
    frame = frame .* window;

    spectrum = abs(fft(frame, NFFT));
    spectrum = log(1 + spectrum(1:NFFT/2+1));

    flux(k) = sum(max(spectrum - previousSpectrum, 0));

    previousSpectrum = spectrum;
end

t = ((0:numFrames-1)*hopSize + windowSize/2)/Fs;

% Adaptive threshold
baseline = movmedian(flux, 51);

threshold = baseline + ...
    2.5*movmedian(abs(flux-baseline), 51) ...
    + 0.03*max(flux);

% Detect onsets
onsetIndices = [];

for k = 2:numFrames-1

    if flux(k) > threshold(k) && ...
       flux(k) > flux(k-1) && ...
       flux(k) >= flux(k+1)

        if isempty(onsetIndices) || ...
           t(k)-t(onsetIndices(end)) >= 0.18

            onsetIndices(end+1) = k;
        end
    end
end

onsetTimes = t(onsetIndices);

% Visualize results
figure;

subplot(2,1,1);
plot((0:length(y)-1)/Fs, y);
hold on;
xline(onsetTimes, 'r');
title('Audio Waveform and Detected Onsets');
xlabel('Time (s)');

subplot(2,1,2);
plot(t, flux);
hold on;
plot(t, threshold, 'k--');
xline(onsetTimes, 'r');
title('Spectral Flux');
xlabel('Time (s)');

fprintf('Detected onsets: %d\n', length(onsetTimes));
subplot(2,1,1);
xlim([8 16]);

subplot(2,1,2);
xlim([8 16]);

% Generate note chart
timestamps = round(onsetTimes(:) * 1000);

pattern = [1 2 3 4 3 2];

lanes = pattern(mod(0:length(timestamps)-1, ...
    length(pattern)) + 1);

lanes = lanes(:);

chart = table(timestamps, lanes, ...
    'VariableNames', {'Timestamp', 'Lane'});

% Export CSV
writetable(chart, 'song_0001_chart.csv');

% Generate Arduino array
fprintf('\nconst Note chart[] = {\n');

for k = 1:height(chart)
    fprintf('    {%d, %d},\n', timestamps(k), lanes(k));
end

fprintf('};\n');