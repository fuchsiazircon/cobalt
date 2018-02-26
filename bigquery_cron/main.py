from google.cloud import bigquery


CSV_FILE = (
    'gs://fuchsia-cobalt-reports-p101-mod-usage/{metric}/report_{metric}_{date}.csv')
DATASET = 'cobalt_mod_usage'
TABLES = {
  '1_101_1': 'module_views',
  '1_101_2': 'module_pairs',
}


def load_data_from_gcs(dataset_id, table_id, metric_id):
  bigquery_client = bigquery.Client()
  dataset_ref = bigquery_client.dataset(dataset_id)
  table_ref = dataset_ref.table(table_id)

  date = datetime.today().strftime("%Y%m%d")
  source = CSV_FILE.format(metric=metric_id, date=date)
  job = bigquery_client.load_table_from_uri(source, table_ref)

  job.result()  # Waits for job to complete

  print('Loaded {} rows into {}:{}.'.format(
      job.output_rows, dataset_id, table_id))


if __name__ == '__main__':
  for metric_id, table_id in TABLES.iteritems():
    load_data_from_gcs('dataset_id', table_id, metric_id)
