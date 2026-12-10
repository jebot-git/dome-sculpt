// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "document-transaction.hpp"
#include <algorithm>
#include <cstdlib>
namespace dome {
ImportSettings Document::import_settings() const {std::lock_guard lock(model_mutex_);return import_view_?import_view_->settings:import_settings_;}
void Document::configure_import(ImportSettings settings) {
  settings.validate();std::lock_guard lock(model_mutex_);
  auto view=import_view_?std::make_shared<ImportView>(*import_view_):nullptr;
  if(view)view->settings=settings;
  Transaction transaction(*this);
  import_settings_=settings;if(view)import_view_=std::move(view);publish_locked(false,false);transaction.commit(false);
}
void Document::browse_import_locked(std::filesystem::path path, bool mounted, std::string preferred_project) {
  if(stopping_.load())throw std::logic_error("Document is stopping");
  if(control_before_ || state_.cut || state_.retopology)throw std::logic_error("Finish the current editor before browsing models");
  if(path.empty()) {
    if(import_view_)path=import_view_->directory;
    else if(!path_.empty())path=path_.parent_path();
    else if(const char *home=std::getenv("HOME"))path=home;
    else path=".";
  }
  if (path.empty()) path = ".";
  auto view=std::make_shared<ImportView>();view->directory=path;view->settings=import_view_?import_view_->settings:import_settings_;
  view->busy=true;
  FileJob job{};job.path=path;job.generation=state_.generation;job.discover_import=true;
  if (mounted && state_.workspace->files.mode == spatial_workspace::FileMode::Projects)
    view->filter = job.browser_filter = BrowserFilter::Projects;
  job.preferred_project = std::move(preferred_project);
  // Keep the worker from dequeuing the candidate before its immutable view and
  // request identity have been published. Failed admission leaves the old
  // scanner's cancellation identity unchanged.
  std::lock_guard lock(file_mutex_);
  if(files_stopping_||files_.size()>=8)throw std::runtime_error("File work queue is full");
  Transaction transaction(*this);
  view->request=transaction.advance_import_request();job.import_request=view->request;
  files_.push_back(std::move(job));
  try {
    import_source_={state_.generation,state_.revision,scene_.active().id,state_.edit_authority};
    if(mounted)state_.workspace->files.request=view->request;
    if (view->filter == BrowserFilter::Projects ||
        (mounted && state_.workspace->files.mode == spatial_workspace::FileMode::Export)) state_.error.clear();
    import_view_=std::move(view);publish_locked(false,false);transaction.commit(false);
  }catch(...){files_.pop_back();throw;}
  file_changed_.notify_one();
}
void Document::open_import_browser(std::filesystem::path path) {
  std::lock_guard lock(model_mutex_);
  browse_import_locked(std::move(path));
}
std::shared_ptr<const ImportView> *Document::parked_import_browser_locked(uint64_t request) {
  auto &location = state_.workspace_location;
  if (import_request_.load() != request || !location || !location->files || !location->files->browser ||
      location->files->browser->request != request ||
      location->files->source != spatial_workspace_source_locked()) return nullptr;
  return &location->files->browser;
}

void Document::discover_import_file(const FileJob &job) {
  auto cancelled=[&]{return stopping_.load() || import_request_.load()!=job.import_request;};
  auto result = job.browser_filter == BrowserFilter::Projects ? scan_project_directory(job.path, cancelled)
      : scan_import_directory(job.path, cancelled);
  if (!job.preferred_project.empty()) {
    const auto entry = std::ranges::find_if(result.entries, [&](const ImportEntry &entry) {
      return entry.project && entry.name == job.preferred_project;
    });
    result.selected = size_t(entry - result.entries.begin());
    if (entry == result.entries.end()) result.error = "Saved recovery file was not found. Choose another project.";
  }
  std::lock_guard lock(model_mutex_);
  if(cancelled() || state_.generation!=job.generation)return;
  auto *parked = parked_import_browser_locked(job.import_request);
  const auto &browser = parked ? *parked : import_view_;
  if (!browser || browser->request != job.import_request) return;
  result.request=job.import_request;result.settings=browser->settings;
  auto view=std::make_shared<const ImportView>(std::move(result));
  if (parked) {
    if (state_.workspace_location->files->mode != spatial_workspace::FileMode::Export &&
        !job.preferred_project.empty() && view->selected < view->entries.size())
      state_.workspace_location->files->page = view->selected / spatial_workspace::asset_source_page_size;
    *parked = std::move(view);
    return;
  }
  Transaction transaction(*this);
  if (!job.preferred_project.empty() && view->selected < view->entries.size() && state_.workspace &&
      state_.workspace->page == spatial_workspace::Page::Files &&
      state_.workspace->files.mode != spatial_workspace::FileMode::Export && owns_spatial_import_locked(*state_.workspace))
    state_.workspace->files.page = view->selected / spatial_workspace::asset_source_page_size;
  import_view_=std::move(view);publish_locked(false,false);transaction.commit(false);
}
void Document::finish_import_scan_error_locked(uint64_t request, std::string error) {
  if (import_request_.load() != request) return;
  auto *parked = parked_import_browser_locked(request);
  const auto &browser = parked ? *parked : import_view_;
  if (!browser || browser->request != request) return;
  auto view = std::make_shared<ImportView>(*browser);
  view->busy = false;
  view->error = std::move(error);
  if (parked) {
    *parked = std::move(view);
    return;
  }
  Transaction transaction(*this);
  import_view_ = std::move(view);
  publish_locked(false, false);
  transaction.commit(false);
}
void Document::update_spatial_saved_project_locked(uint64_t request, const SceneDirectoryIdentity &directory,
                                                  const std::string &filename, const SceneFileIdentity &file) {
  using namespace spatial_workspace;
  auto *parked = parked_import_browser_locked(request);
  if (!parked && (!state_.workspace || state_.workspace->page != Page::Files ||
      state_.workspace->files.mode != FileMode::Projects || !owns_spatial_import_locked(*state_.workspace))) return;
  auto &listing = parked ? *parked : import_view_;
  if (listing->filter != BrowserFilter::Projects || listing->request != request ||
      listing->directory_identity != directory) return;
  const auto &browser = *listing;
  const auto entry = std::ranges::find(browser.entries, filename, &ImportEntry::name);
  if (entry == browser.entries.end() || !entry->project || *entry->project == file) return;
  const auto index = size_t(entry - browser.entries.begin());
  std::shared_ptr<ImportView> next;
  try { next = std::make_shared<ImportView>(browser); }
  catch (const std::bad_alloc &) { return; }
  next->entries[index].project = file;
  if (!parked && browser.selected == index) {
    auto &tray = state_.workspace->files;
    tray.open_review.reset();
    if (tray.press && (tray.press->hit == files_apply_hit || tray.press->hit == files_confirm_open_hit))
      tray.press.reset();
  }
  listing = std::move(next);
}
bool Document::import_command_enabled_locked(SpatialCommand c) const {
  if(stopping_.load())return false;
  if(c==SpatialCommand::ImportCancel)return bool(import_view_);
  if(control_before_)return false;
  if(c==SpatialCommand::ImportBrowse)return !import_view_ || !import_view_->busy;
  if(!import_view_ || import_view_->busy || import_view_->filter != BrowserFilter::Models)return false;
  if(c==SpatialCommand::ImportApply)return !state_.object_grabbing && !(state_.isolate_held && state_.held_object) && !state_.asset_busy && !state_.recovery_busy && !control_before_ &&
      !action_active_locked() && !state_.retopology && !state_.cut &&
      import_view_->selected<import_view_->entries.size() && !import_view_->entries[import_view_->selected].directory;
  if(c==SpatialCommand::ImportOpen)return import_view_->selected<import_view_->entries.size() && import_view_->entries[import_view_->selected].directory;
  if(c==SpatialCommand::ImportPrevious || c==SpatialCommand::ImportNext)return !import_view_->entries.empty();
  return true;
}
void Document::import_command_locked(SpatialCommand c) {
  if(!import_command_enabled_locked(c))return;
  if(c==SpatialCommand::ImportCancel){
    Transaction transaction(*this);
    if(state_.controls.parameter==VrParameter::ImportUnitScale)finish_control_locked(false);
    transaction.invalidate_import();publish_locked(false,false);transaction.commit(false);return;
  }
  if(c==SpatialCommand::ImportBrowse){
    browse_import_locked();return;
  }
  if(c==SpatialCommand::ImportOpen){browse_import_locked(import_view_->directory/import_view_->entries[import_view_->selected].name);return;}
  if(c==SpatialCommand::ImportParent){browse_import_locked(import_view_->directory.parent_path());return;}
  if(c==SpatialCommand::ImportApply){auto path=import_view_->directory/import_view_->entries[import_view_->selected].name;import_asset_locked(path,import_view_->settings,import_source_);return;}
  auto next=std::make_shared<ImportView>(*import_view_);next->error.clear();
  if(c==SpatialCommand::ImportPrevious)next->selected=(next->selected+next->entries.size()-1)%next->entries.size();
  else if(c==SpatialCommand::ImportNext)next->selected=(next->selected+1)%next->entries.size();
  else if(c==SpatialCommand::ImportUnits)next->settings.choices.units=ImportUnits((int(next->settings.choices.units)+1)%5);
  else if(c==SpatialCommand::ImportFormat)next->settings.choices.format=ImportSourceFormat((int(next->settings.choices.format)+1)%5);
  else if(c==SpatialCommand::ImportMaterials)next->settings.choices.materials=!next->settings.choices.materials;
  else if(c==SpatialCommand::ImportTextureAtlas)next->settings.prepare_texture_atlas=!next->settings.prepare_texture_atlas;
  else if(c==SpatialCommand::ImportDefaults)next->settings={};
  else if(c==SpatialCommand::ImportAxes)next->settings.choices.axes=ImportAxes((int(next->settings.choices.axes)+1)%3);
  else if(c==SpatialCommand::ImportNormals)next->settings.choices.normals=ImportNormals((int(next->settings.choices.normals)+1)%3);
  else if(c==SpatialCommand::ImportResolution)next->settings.paint_resolution=next->settings.paint_resolution==2048?64:next->settings.paint_resolution*2;
  else throw std::invalid_argument("Unknown import action");
  next->settings.validate();Transaction transaction(*this);import_view_=std::move(next);
  publish_locked(false,false);transaction.commit(false);
}
void Document::import_action(SpatialCommand command) {
  if(!import_command(command))throw std::invalid_argument("Expected an import action");
  std::lock_guard lock(model_mutex_);import_command_locked(command);
}
} // namespace dome
