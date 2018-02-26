#!/usr/bin/env python
# Copyright 2018 The Fuchsia Authors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#    http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""Cron job to mirror GCS data in BigQuery for module usage metric."""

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
