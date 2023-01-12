#include <iomanip>
#include <sstream>

#include <gtest/gtest.h>

#include "src/logging.h"
#include "src/test/test.pb.h"

namespace cobalt::test::stuff {

std::string Mebis(size_t bytes) {
  std::stringstream ss;
  ss << std::setprecision(3) << bytes / 1024.0 / 1024.0;
  ss << " MiB";
  return ss.str();
}

TEST(TestProtoSize, NestedMaps) {
  google::protobuf::Arena arena;
  google::protobuf::Arena arena2;
  google::protobuf::Arena arena3;
  MapA *a = google::protobuf::Arena::CreateMessage<MapA>(&arena);
  RepeatedA *ar = google::protobuf::Arena::CreateMessage<RepeatedA>(&arena2);
  FlatRepeated *fr = google::protobuf::Arena::CreateMessage<FlatRepeated>(&arena3);

  for (int ax = 0; ax < 50; ax++) {
    MapB *b = &(*a->mutable_by_id_a())[ax];
    A *ar_inner = ar->add_a();
    ar_inner->set_id(ax);
    for (int bx = 0; bx < 50; bx++) {
      MapC *c = &(*b->mutable_by_id_b())[bx];
      B *br_inner = ar_inner->mutable_b()->add_b();
      br_inner->set_id(bx);
      for (int cx = 0; cx < 50; cx++) {
        MapD *d = &(*c->mutable_by_id_c())[cx];
        C *cr_inner = br_inner->mutable_c()->add_c();
        cr_inner->set_id(cx);
        for (int dx = 0; dx < 1; dx++) {
          D *dr_inner = cr_inner->mutable_d()->add_d();
          dr_inner->set_id(dx);
          {
            TheData *data = dr_inner->mutable_data();
            data->add_datum(10 * ax);
            data->add_datum(10 * bx);
            data->add_datum(10 * cx);
            data->add_datum(10 * dx);
            data->add_datum(10 * ax * 2);
            data->add_datum(10 * bx * 2);
            data->add_datum(10 * cx * 2);
            data->add_datum(10 * dx * 2);
          }

          {
            TheData *data = &(*d->mutable_by_id_d())[dx];
            data->add_datum(10 * ax);
            data->add_datum(10 * bx);
            data->add_datum(10 * cx);
            data->add_datum(10 * dx);
            data->add_datum(10 * ax * 2);
            data->add_datum(10 * bx * 2);
            data->add_datum(10 * cx * 2);
            data->add_datum(10 * dx * 2);
          }

          FlatMap *m = fr->add_m();
          m->set_a(ax);
          m->set_b(bx);
          m->set_c(cx);
          m->set_d(dx);
          {
            TheData *data = m->mutable_data();
            data->add_datum(10 * ax);
            data->add_datum(10 * bx);
            data->add_datum(10 * cx);
            data->add_datum(10 * dx);
            data->add_datum(10 * ax * 2);
            data->add_datum(10 * bx * 2);
            data->add_datum(10 * cx * 2);
            data->add_datum(10 * dx * 2);
          }
        }
      }
    }
  }

  LOG(INFO) << "Nested Maps in memory:     " << Mebis(arena.SpaceUsed());
  LOG(INFO) << "Nested Maps on disk:       " << Mebis(a->SerializeAsString().length());

  LOG(INFO) << "Nested repeated in memory: " << Mebis(arena2.SpaceUsed());
  LOG(INFO) << "Nested repeated on disk:   " << Mebis(ar->SerializeAsString().length());

  LOG(INFO) << "Flat repeated in memory:   " << Mebis(arena3.SpaceUsed());
  LOG(INFO) << "Flat repeated on disk:     " << Mebis(fr->SerializeAsString().length());
}

}  // namespace cobalt::test::stuff
