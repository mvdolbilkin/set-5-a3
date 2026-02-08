import pandas as pd
import matplotlib.pyplot as plt

INPUT_FILE = 'compact_hll_results.csv'
OUTPUT_IMG_1 = 'plot_comparison_compact.png'
OUTPUT_IMG_2 = 'plot_statistics_compact.png'

try:
    df = pd.read_csv(INPUT_FILE)
except FileNotFoundError:
    print(f"Ошибка: Файл '{INPUT_FILE}' не найден. Сначала запустите C++ программу.")
    exit()
plt.style.use('ggplot') 
plt.figure(figsize=(10, 6))
run_0 = df[df['RunID'] == 0]
plt.plot(run_0['TrueCount'], run_0['TrueCount'], 
         linestyle='--', color='gray', linewidth=2, label='Истинное значение')

plt.plot(run_0['TrueCount'], run_0['Estimate'], 
         marker='o', markersize=4, color='tab:orange', label='Оценка Compact HLL')

plt.title('Compact HLL: Точность оценки (один запуск)')
plt.xlabel('Количество уникальных элементов')
plt.ylabel('Оценка алгоритма')
plt.legend()
plt.grid(True)
plt.savefig(OUTPUT_IMG_1, dpi=300)
print(f"График сохранен: {OUTPUT_IMG_1}")
plt.figure(figsize=(10, 6))
stats = df.groupby('StepPercent').agg({
    'TrueCount': 'mean',      
    'Estimate': ['mean', 'std']
})
x = stats['TrueCount']['mean']
mean_est = stats['Estimate']['mean']
std_dev = stats['Estimate']['std']
plt.fill_between(x, mean_est - std_dev, mean_est + std_dev, 
                 color='tab:orange', alpha=0.3, label='Область неопределенности')
plt.plot(x, mean_est, color='tab:orange', linewidth=2, label='Средняя оценка Compact HLL')
plt.plot(x, x, linestyle='--', color='black', alpha=0.5, label='Истинное значение')
plt.title('Compact HLL: Статистическая стабильность')
plt.xlabel('Количество уникальных элементов')
plt.ylabel('Оценка')
plt.legend()
plt.grid(True)
plt.savefig(OUTPUT_IMG_2, dpi=300)
print(f"График сохранен: {OUTPUT_IMG_2}")
